/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   April 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

#include "win32_window.h"

#include "win32_map_key.h"
#include "win32_platform.h"
#include "win32_system_function.h"

#include "common/window_controller.h"

#include "vertexnova/xwin/input_mapping.h"

#include <windowsx.h>

#include <algorithm>
#include <array>

namespace vne::xwin {
namespace {

/** Drives on_live_resize while the user holds a resize drag still. */
constexpr UINT_PTR kLiveResizeTimer = 0x564E45;
constexpr UINT kLiveResizeInterval = 16;  // ms
/** The low four bits of a WM_SYSCOMMAND belong to Windows. */
constexpr WPARAM kSystemCommandMask = 0xFFF0U;

/** One bit per mouse button, for capture. */
constexpr unsigned int kLeftBit = 1U << 0U;
constexpr unsigned int kRightBit = 1U << 1U;
constexpr unsigned int kMiddleBit = 1U << 2U;
constexpr unsigned int kBackBit = 1U << 3U;
constexpr unsigned int kForwardBit = 1U << 4U;

/** Asks the desktop compositor to honour the alpha the renderer writes. */
void enableTransparency(HWND window) noexcept {
    struct BlurBehind {  // DWM_BLURBEHIND, declared here to load dwmapi only when needed
        DWORD flags;
        BOOL enable;
        HRGN region;
        BOOL transition_on_maximized;
    };
    using EnableBlurFn = HRESULT(WINAPI*)(HWND, const BlurBehind*);
    static const auto s_enable_blur = systemFunction<EnableBlurFn>(L"dwmapi.dll", "DwmEnableBlurBehindWindow");
    if (s_enable_blur == nullptr) {
        return;
    }
    // An empty blur region: per-pixel alpha without any blur.
    constexpr DWORD kEnable = 0x1;
    constexpr DWORD kRegion = 0x2;
    const HRGN region = CreateRectRgn(0, 0, -1, -1);
    const BlurBehind blur{kEnable | kRegion, TRUE, region, FALSE};
    s_enable_blur(window, &blur);
    DeleteObject(region);
}

unsigned int buttonBit(UINT message, WPARAM wparam) noexcept {
    switch (message) {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
            return kLeftBit;
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
            return kRightBit;
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
            return kMiddleBit;
        default:
            return GET_XBUTTON_WPARAM(wparam) == XBUTTON1 ? kBackBit : kForwardBit;
    }
}

}  // namespace

// -------------------------------------------------------------------------------------------------
// Messages
// -------------------------------------------------------------------------------------------------

LRESULT CALLBACK Win32NativeWindow::windowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lparam);
        auto* self = static_cast<Win32NativeWindow*>(create->lpCreateParams);
        self->hwnd_ = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto* self = reinterpret_cast<Win32NativeWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (self == nullptr) {
        return DefWindowProcW(window, message, wparam, lparam);
    }
    if (message == WM_NCDESTROY) {
        // destroy() detaches first, so somebody else is destroying the window.
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        self->hwnd_ = nullptr;
        self->controller_.notifyDestroyed();
        return DefWindowProcW(window, message, wparam, lparam);
    }
    return self->handleMessage(message, wparam, lparam);
}

LRESULT Win32NativeWindow::handleMessage(UINT message, WPARAM wparam, LPARAM lparam) {
    // A callback further down may destroy this window, which clears hwnd_.
    const HWND window = hwnd_;
    switch (message) {
        case WM_CLOSE:
            controller_.requestClose();
            return 0;
        case WM_SIZE:
            handleSize(wparam);
            return 0;
        case WM_MOVE:
            reportPosition();
            updateCursorClip();
            return 0;
        case WM_DPICHANGED: {
            // The suggested frame keeps the window the same physical size on the new monitor.
            const auto* suggested = reinterpret_cast<const RECT*>(lparam);
            controller_.notifyScale(static_cast<float>(HIWORD(wparam)) / static_cast<float>(USER_DEFAULT_SCREEN_DPI));
            SetWindowPos(window,
                         nullptr,
                         suggested->left,
                         suggested->top,
                         suggested->right - suggested->left,
                         suggested->bottom - suggested->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        // While an edge or the title bar is dragged, the application's loop is parked inside
        // DefWindowProc, so on_live_resize is called from here.
        case WM_ENTERSIZEMOVE:
            is_in_size_move_ = true;
            return 0;
        case WM_EXITSIZEMOVE:
            KillTimer(window, kLiveResizeTimer);
            is_in_size_move_ = false;
            return 0;
        case WM_TIMER:
            if (wparam == kLiveResizeTimer) {
                controller_.liveResizeTick();
                return 0;
            }
            break;
        case WM_GETMINMAXINFO: {
            auto* info = reinterpret_cast<MINMAXINFO*>(lparam);
            if (!is_covering_ && limits_.has_min_size) {
                const SIZE frame = frameSize(limits_.min_size.width, limits_.min_size.height);
                info->ptMinTrackSize = {frame.cx, frame.cy};
            }
            if (!is_covering_ && limits_.has_max_size) {
                const SIZE frame = frameSize(limits_.max_size.width, limits_.max_size.height);
                info->ptMaxTrackSize = {frame.cx, frame.cy};
            }
            return 0;
        }
        case WM_SETFOCUS:
            controller_.notifyFocus(true);
            updatePointerLock();
            return 0;
        case WM_KILLFOCUS:
            controller_.notifyFocus(false);
            updatePointerLock();
            return 0;
        case WM_SETCURSOR:
            if (cursor_ != WindowCursor::eNormal && LOWORD(lparam) == HTCLIENT) {
                SetCursor(nullptr);
                return TRUE;
            }
            break;
        case WM_KEYDOWN:
        case WM_KEYUP:
            handleKey(message, wparam, lparam);
            return 0;
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
            handleKey(message, wparam, lparam);
            break;  // Alt+F4 and friends stay with the system
        case WM_SYSCOMMAND:
            // A lone Alt or F10 would enter a menu loop that stalls the application.
            if ((wparam & kSystemCommandMask) == SC_KEYMENU) {
                return 0;
            }
            break;
        case WM_CHAR:
            handleChar(static_cast<wchar_t>(wparam));
            return 0;
        case WM_MOUSEMOVE:
            handleMotion(lparam);
            return 0;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
            handleButton(message, wparam, lparam);
            return 0;
        case WM_XBUTTONDOWN:
        case WM_XBUTTONUP:
            handleButton(message, wparam, lparam);
            return TRUE;
        case WM_CAPTURECHANGED:
            held_buttons_ = 0U;
            return 0;
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
            handleWheel(message, wparam, lparam);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

void Win32NativeWindow::handleKey(UINT message, WPARAM wparam, LPARAM lparam) {
    const bool pressed = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
    controller_.dispatchKey(controller_.mapKey(packWin32NativeKey(wparam, static_cast<std::uintptr_t>(lparam))),
                            pressed,
                            modifiers());
}

void Win32NativeWindow::handleMotion(LPARAM lparam) {
    const POINT point{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
    if (!is_pointer_locked_) {
        controller_.dispatchMouseMove(point.x, point.y, modifiers());
        return;
    }
    const POINT last = last_pointer_;
    last_pointer_ = point;
    controller_.dispatchMouseDelta(point.x - last.x, point.y - last.y, modifiers());
}

void Win32NativeWindow::handleButton(UINT message, WPARAM wparam, LPARAM lparam) {
    const bool pressed = message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN
                         || message == WM_XBUTTONDOWN;
    const HWND window = hwnd_;
    // Capture while any button is down, so a drag that leaves the window still gets its release.
    if (pressed) {
        if (held_buttons_ == 0U) {
            SetCapture(window);
        }
        held_buttons_ |= buttonBit(message, wparam);
    } else {
        held_buttons_ &= ~buttonBit(message, wparam);
        if (held_buttons_ == 0U && GetCapture() == window) {
            ReleaseCapture();
        }
    }
    controller_.dispatchMouseButton(controller_.mapButton(packWin32Mouse(message, wparam)),
                                    pressed,
                                    GET_X_LPARAM(lparam),
                                    GET_Y_LPARAM(lparam),
                                    modifiers());
}

void Win32NativeWindow::handleWheel(UINT message, WPARAM wparam, LPARAM lparam) {
    const float notches = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wparam)) / static_cast<float>(WHEEL_DELTA);
    // Unlike the other mouse messages, the wheel reports screen coordinates.
    POINT point{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
    ScreenToClient(hwnd_, &point);
    if (message == WM_MOUSEWHEEL) {
        controller_.dispatchScroll(0.0F, notches, point.x, point.y, modifiers());
    } else {
        // Windows counts to the right as positive; events count to the left.
        controller_.dispatchScroll(-notches, 0.0F, point.x, point.y, modifiers());
    }
}

void Win32NativeWindow::handleChar(wchar_t character) {
    if (IS_HIGH_SURROGATE(character)) {
        high_surrogate_ = character;
        return;
    }
    std::array<wchar_t, 3> wide{character, 0, 0};  // two halves of a surrogate pair and the terminator
    if (IS_LOW_SURROGATE(character) && high_surrogate_ != 0) {
        wide[0] = high_surrogate_;
        wide[1] = character;
    }
    high_surrogate_ = 0;
    controller_.dispatchText(wideToUtf8(wide.data()).c_str());
}

void Win32NativeWindow::handleSize(WPARAM kind) {
    if (kind == SIZE_MINIMIZED) {
        controller_.notifyMinimized(true);
        return;
    }
    controller_.notifyMinimized(false);
    if (!is_covering_) {
        controller_.notifyMode(kind == SIZE_MAXIMIZED ? WindowMode::eMaximized : WindowMode::eWindowed);
    }
    reportGeometry();
    updateCursorClip();
    // WM_ENTERSIZEMOVE also starts title-bar moves; only a size change proves this is a resize.
    if (is_in_size_move_) {
        SetTimer(hwnd_, kLiveResizeTimer, kLiveResizeInterval, nullptr);
        controller_.liveResizeTick();
    }
}

void Win32NativeWindow::reportGeometry() {
    RECT client{};
    if (hwnd_ == nullptr || IsIconic(hwnd_) != 0 || GetClientRect(hwnd_, &client) == 0) {
        return;
    }
    const WindowSize size{static_cast<uint32_t>(client.right), static_cast<uint32_t>(client.bottom)};
    controller_.notifyResize(size, size);  // per-monitor aware: window units are pixels
}

void Win32NativeWindow::reportPosition() {
    RECT frame{};
    // A minimized window is parked far off screen; that is not a position.
    if (hwnd_ != nullptr && IsIconic(hwnd_) == 0 && GetWindowRect(hwnd_, &frame) != 0) {
        controller_.notifyMove({frame.left, frame.top});
    }
}

void Win32NativeWindow::updatePointerLock() {
    const bool lock = cursor_ == WindowCursor::eDisabled && hwnd_ != nullptr && controller_.isFocused();
    if (lock == is_pointer_locked_) {
        return;
    }
    is_pointer_locked_ = lock;
    if (lock) {
        GetCursorPos(&saved_pointer_);
        last_pointer_ = saved_pointer_;
        ScreenToClient(hwnd_, &last_pointer_);
        platform_.setPointerOwner(this);
        updateCursorClip();
        centerPointer();
    } else {
        ClipCursor(nullptr);
        SetCursorPos(saved_pointer_.x, saved_pointer_.y);
        if (platform_.pointerOwner() == this) {
            platform_.setPointerOwner(nullptr);
        }
    }
    controller_.notifyPointerLock(lock);
}

void Win32NativeWindow::centerPointer() {
    RECT client{};
    if (!is_pointer_locked_ || hwnd_ == nullptr || GetClientRect(hwnd_, &client) == 0) {
        return;
    }
    const POINT center{client.right / 2, client.bottom / 2};
    if (last_pointer_.x == center.x && last_pointer_.y == center.y) {
        return;
    }
    POINT screen = center;
    ClientToScreen(hwnd_, &screen);
    SetCursorPos(screen.x, screen.y);
    // Windows makes WM_MOUSEMOVE from the position at the time it is read, so the next one counts from here.
    last_pointer_ = center;
}

void Win32NativeWindow::updateCursorClip() const {
    if (!is_pointer_locked_ || hwnd_ == nullptr) {
        return;
    }
    RECT client{};
    GetClientRect(hwnd_, &client);
    MapWindowPoints(hwnd_, nullptr, reinterpret_cast<POINT*>(&client), 2);
    ClipCursor(&client);
}

uint8_t Win32NativeWindow::modifiers() const {
    return controller_.mapModifiers(mapWin32ModifierFlags());
}

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

Win32NativeWindow::Win32NativeWindow(WindowController& controller, Win32Platform& platform) noexcept
    : controller_(controller)
    , platform_(platform) {}

Win32NativeWindow::~Win32NativeWindow() {
    destroy();
}

bool Win32NativeWindow::create(const WindowDescriptor& descriptor, std::string& error) {
    const DWORD window_style = descriptor.decorated ? WS_OVERLAPPEDWINDOW : (WS_POPUP | WS_MINIMIZEBOX);
    const std::wstring title = utf8ToWide(descriptor.title);
    // Created small and sized below, once the monitor and its DPI are known.
    const HWND window = CreateWindowExW(0,
                                        Win32Platform::kWindowClass,
                                        title.c_str(),
                                        window_style,
                                        descriptor.position.x,
                                        descriptor.position.y,
                                        1,
                                        1,
                                        nullptr,
                                        nullptr,
                                        GetModuleHandleW(nullptr),
                                        this);
    if (window == nullptr) {
        error = "CreateWindowExW failed, error " + std::to_string(GetLastError()) + ".";
        return false;
    }
    show_command_ = descriptor.focused ? SW_SHOWNORMAL : SW_SHOWNOACTIVATE;
    if (descriptor.transparent) {
        enableTransparency(window);
    }
    controller_.notifyScale(static_cast<float>(Win32Platform::dpiOf(window))
                            / static_cast<float>(USER_DEFAULT_SCREEN_DPI));
    setSize(descriptor.size.width, descriptor.size.height);
    reportGeometry();
    reportPosition();
    return true;
}

void Win32NativeWindow::destroy() {
    cursor_ = WindowCursor::eNormal;
    updatePointerLock();
    if (hwnd_ != nullptr) {
        // Detach first: messages sent during destruction must not reach the controller again.
        const HWND window = hwnd_;
        hwnd_ = nullptr;
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        DestroyWindow(window);
    }
    if (icon_ != nullptr) {
        DestroyIcon(icon_);
        icon_ = nullptr;
    }
}

void Win32NativeWindow::show() {
    ShowWindow(hwnd_, show_command_);
    UpdateWindow(hwnd_);
    show_command_ = SW_SHOW;
}

void Win32NativeWindow::hide() {
    ShowWindow(hwnd_, SW_HIDE);
}

// -------------------------------------------------------------------------------------------------
// Setters
// -------------------------------------------------------------------------------------------------

void Win32NativeWindow::setTitle(const std::string& utf8_title) {
    SetWindowTextW(hwnd_, utf8ToWide(utf8_title).c_str());
}

void Win32NativeWindow::setMode(WindowMode mode, uint32_t monitor) {
    if (mode == WindowMode::eFullscreen || mode == WindowMode::eBorderless) {
        // Windows has one way to do both: an undecorated window over the whole monitor.
        cover(monitor);
        controller_.notifyMode(mode);
        return;
    }
    uncover();
    const bool visible = IsWindowVisible(hwnd_) != 0;
    if (mode == WindowMode::eMaximized) {
        if (visible) {
            ShowWindow(hwnd_, SW_MAXIMIZE);
        } else {
            show_command_ = SW_SHOWMAXIMIZED;
        }
    } else if (visible && IsZoomed(hwnd_) != 0) {
        ShowWindow(hwnd_, SW_RESTORE);
    } else if (!visible) {
        show_command_ = SW_SHOWNORMAL;
    }
    controller_.notifyMode(mode);
}

void Win32NativeWindow::cover(uint32_t monitor) {
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    GetMonitorInfoW(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST), &info);
    RECT target = info.rcMonitor;
    const std::vector<MonitorInfo> monitors = platform_.monitors();
    if (monitor < monitors.size()) {
        const WindowBounds& bounds = monitors[monitor].bounds;
        target = {bounds.position.x,
                  bounds.position.y,
                  bounds.position.x + static_cast<LONG>(bounds.size.width),
                  bounds.position.y + static_cast<LONG>(bounds.size.height)};
    }
    const bool visible = IsWindowVisible(hwnd_) != 0;
    if (!is_covering_) {
        is_covering_ = true;
        saved_style_ = style();
        saved_placement_.length = sizeof(saved_placement_);
        GetWindowPlacement(hwnd_, &saved_placement_);
    }
    setStyle(WS_POPUP | (visible ? WS_VISIBLE : 0U));
    SetWindowPos(hwnd_,
                 HWND_TOP,
                 target.left,
                 target.top,
                 target.right - target.left,
                 target.bottom - target.top,
                 SWP_FRAMECHANGED | SWP_NOACTIVATE);
}

void Win32NativeWindow::uncover() {
    if (!is_covering_) {
        return;
    }
    is_covering_ = false;
    const bool visible = IsWindowVisible(hwnd_) != 0;
    setStyle((saved_style_ & ~static_cast<DWORD>(WS_VISIBLE)) | (visible ? WS_VISIBLE : 0U));
    if (!visible) {
        saved_placement_.showCmd = SW_HIDE;
    }
    SetWindowPlacement(hwnd_, &saved_placement_);
    SetWindowPos(hwnd_,
                 nullptr,
                 0,
                 0,
                 0,
                 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void Win32NativeWindow::setPosition(int32_t x, int32_t y) {
    if (!is_covering_) {
        SetWindowPos(hwnd_, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void Win32NativeWindow::setSize(uint32_t width, uint32_t height) {
    if (is_covering_) {
        return;
    }
    const SIZE frame = frameSize(width, height);
    if (IsZoomed(hwnd_) != 0) {
        ShowWindow(hwnd_, SW_RESTORE);
    }
    SetWindowPos(hwnd_, nullptr, 0, 0, frame.cx, frame.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void Win32NativeWindow::setLimits(const WindowLimits& limits) {
    limits_ = limits;
    RECT frame{};
    if (!is_covering_ && GetWindowRect(hwnd_, &frame) != 0) {
        // Re-applying the size makes Windows ask for the limits and clamp to them.
        SetWindowPos(hwnd_,
                     nullptr,
                     0,
                     0,
                     frame.right - frame.left,
                     frame.bottom - frame.top,
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void Win32NativeWindow::setResizable(bool enabled) {
    constexpr DWORD kResizeBits = WS_THICKFRAME | WS_MAXIMIZEBOX;
    const DWORD current = is_covering_ ? saved_style_ : style();
    if ((current & WS_POPUP) != 0U) {
        return;  // undecorated windows have no frame to drag
    }
    const DWORD wanted = enabled ? (current | kResizeBits) : (current & ~kResizeBits);
    if (is_covering_) {
        saved_style_ = wanted;
        return;
    }
    setStyle(wanted);
    SetWindowPos(hwnd_,
                 nullptr,
                 0,
                 0,
                 0,
                 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void Win32NativeWindow::setAlwaysOnTop(bool enabled) {
    SetWindowPos(hwnd_, enabled ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void Win32NativeWindow::setCursor(WindowCursor cursor) {
    cursor_ = cursor;
    updatePointerLock();
    // WM_SETCURSOR only arrives when the pointer moves; apply it now if the pointer is here.
    POINT point{};
    if (GetCursorPos(&point) != 0 && WindowFromPoint(point) == hwnd_) {
        SetCursor(cursor == WindowCursor::eNormal ? LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW))
                                                  : nullptr);
    }
}

void Win32NativeWindow::setIcon(std::span<const uint8_t> rgba, uint32_t width, uint32_t height) {
    BITMAPV5HEADER header{};
    header.bV5Size = sizeof(header);
    header.bV5Width = static_cast<LONG>(width);
    header.bV5Height = -static_cast<LONG>(height);  // top-down
    header.bV5Planes = 1;
    header.bV5BitCount = 32;
    header.bV5Compression = BI_BITFIELDS;
    header.bV5RedMask = 0x00FF0000U;
    header.bV5GreenMask = 0x0000FF00U;
    header.bV5BlueMask = 0x000000FFU;
    header.bV5AlphaMask = 0xFF000000U;

    void* bits = nullptr;
    HDC screen = GetDC(nullptr);
    HBITMAP color = CreateDIBSection(screen, reinterpret_cast<BITMAPINFO*>(&header), DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, screen);
    if (color == nullptr) {
        return;
    }
    auto* target = static_cast<uint8_t*>(bits);
    for (std::size_t i = 0; i < rgba.size(); i += 4U) {
        target[i + 0U] = rgba[i + 2U];
        target[i + 1U] = rgba[i + 1U];
        target[i + 2U] = rgba[i + 0U];
        target[i + 3U] = rgba[i + 3U];
    }
    HBITMAP mask = CreateBitmap(static_cast<int>(width), static_cast<int>(height), 1, 1, nullptr);
    ICONINFO info{};
    info.fIcon = TRUE;
    info.hbmColor = color;
    info.hbmMask = mask;
    HICON icon = CreateIconIndirect(&info);
    DeleteObject(color);
    DeleteObject(mask);
    if (icon == nullptr) {
        return;
    }
    SendMessageW(hwnd_, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
    SendMessageW(hwnd_, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
    if (icon_ != nullptr) {
        DestroyIcon(icon_);
    }
    icon_ = icon;
}

void Win32NativeWindow::minimize() {
    if (IsWindowVisible(hwnd_) != 0) {
        ShowWindow(hwnd_, SW_MINIMIZE);
    }
}

void Win32NativeWindow::restore() {
    ShowWindow(hwnd_, SW_RESTORE);
}

void Win32NativeWindow::activate() {
    SetForegroundWindow(hwnd_);
    SetFocus(hwnd_);
}

// -------------------------------------------------------------------------------------------------
// Getters
// -------------------------------------------------------------------------------------------------

DWORD Win32NativeWindow::style() const noexcept {
    return static_cast<DWORD>(GetWindowLongPtrW(hwnd_, GWL_STYLE));
}

DWORD Win32NativeWindow::extendedStyle() const noexcept {
    return static_cast<DWORD>(GetWindowLongPtrW(hwnd_, GWL_EXSTYLE));
}

void Win32NativeWindow::setStyle(DWORD window_style) const noexcept {
    SetWindowLongPtrW(hwnd_, GWL_STYLE, static_cast<LONG_PTR>(window_style));
}

SIZE Win32NativeWindow::frameSize(uint32_t width, uint32_t height) const noexcept {
    RECT rect{0, 0, static_cast<LONG>(width), static_cast<LONG>(height)};
    Win32Platform::frameFromClient(rect, style(), extendedStyle(), Win32Platform::dpiOf(hwnd_));
    return {rect.right - rect.left, rect.bottom - rect.top};
}

NativeWindowHandle Win32NativeWindow::nativeHandle() const {
    NativeWindowHandle handle{};
    handle.api = WindowAPI::eWin32Window;
    handle.hwnd = hwnd_;
    return handle;
}

}  // namespace vne::xwin
