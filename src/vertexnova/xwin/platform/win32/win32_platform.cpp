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

#include "win32_platform.h"

#include "win32_window.h"

#include <algorithm>

namespace vne::xwin {
namespace {

/** Looks up a function that older Windows versions do not have. */
template<typename Function>
Function systemFunction(const wchar_t* library, const char* name) noexcept {
    HMODULE module = GetModuleHandleW(library);
    if (module == nullptr) {
        module = LoadLibraryW(library);
    }
    if (module == nullptr) {
        return nullptr;
    }
    return reinterpret_cast<Function>(reinterpret_cast<void*>(GetProcAddress(module, name)));
}

UINT monitorDpi(HMONITOR monitor) noexcept {
    using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
    static const auto get_dpi = systemFunction<GetDpiForMonitorFn>(L"shcore.dll", "GetDpiForMonitor");
    UINT x = USER_DEFAULT_SCREEN_DPI;
    UINT y = USER_DEFAULT_SCREEN_DPI;
    constexpr int kEffectiveDpi = 0;
    if (get_dpi == nullptr || FAILED(get_dpi(monitor, kEffectiveDpi, &x, &y))) {
        return USER_DEFAULT_SCREEN_DPI;
    }
    return x;
}

WindowBounds toBounds(const RECT& rect) noexcept {
    WindowBounds bounds;
    bounds.position = {rect.left, rect.top};
    bounds.size = {static_cast<uint32_t>(rect.right - rect.left), static_cast<uint32_t>(rect.bottom - rect.top)};
    return bounds;
}

BOOL CALLBACK collectMonitor(HMONITOR handle, HDC /*dc*/, LPRECT /*rect*/, LPARAM data) {
    auto& monitors = *reinterpret_cast<std::vector<MonitorInfo>*>(data);
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(handle, reinterpret_cast<MONITORINFO*>(&info)) == 0) {
        return TRUE;
    }
    MonitorInfo monitor;
    monitor.name = wideToUtf8(info.szDevice);
    monitor.bounds = toBounds(info.rcMonitor);
    monitor.work_area = toBounds(info.rcWork);
    monitor.dpi_scale = static_cast<float>(monitorDpi(handle)) / static_cast<float>(USER_DEFAULT_SCREEN_DPI);
    monitor.is_primary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;
    monitor.index = static_cast<uint32_t>(monitors.size());
    DEVMODEW mode{};
    mode.dmSize = sizeof(mode);
    if (EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) != 0 && mode.dmDisplayFrequency > 1U) {
        monitor.refresh_rate_hz = mode.dmDisplayFrequency;
    }
    monitors.push_back(std::move(monitor));
    return TRUE;
}

}  // namespace

std::wstring utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int length = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (length <= 0) {
        return {};
    }
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), length);
    return wide;
}

std::string wideToUtf8(const wchar_t* wide) {
    const int length = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
    if (length <= 1) {
        return {};
    }
    std::string utf8(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8.data(), length, nullptr, nullptr);
    utf8.resize(static_cast<std::size_t>(length) - 1U);  // the terminator
    return utf8;
}

// -------------------------------------------------------------------------------------------------
// Events
// -------------------------------------------------------------------------------------------------

void Win32Platform::pumpEvents() {
    // The whole thread queue, not one window at a time, or thread messages pile up.
    MSG message{};
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE) != 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

Win32Platform::~Win32Platform() {
    disconnect();
}

bool Win32Platform::connect(std::string& error) {
    // Process wide and only possible once; a host that already chose keeps its choice.
    using SetAwarenessFn = BOOL(WINAPI*)(HANDLE);
    if (const auto set_awareness = systemFunction<SetAwarenessFn>(L"user32.dll", "SetProcessDpiAwarenessContext")) {
        const auto per_monitor_v2 = reinterpret_cast<HANDLE>(static_cast<LONG_PTR>(-4));
        set_awareness(per_monitor_v2);
    } else {
        SetProcessDPIAware();
    }

    WNDCLASSEXW window_class{};
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_OWNDC;
    window_class.lpfnWndProc = &Win32NativeWindow::windowProc;
    window_class.hInstance = GetModuleHandleW(nullptr);
    window_class.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
    window_class.lpszClassName = kWindowClass;
    if (RegisterClassExW(&window_class) != 0) {
        class_registered_ = true;
    } else if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        error = "RegisterClassExW failed, error " + std::to_string(GetLastError()) + ".";
        return false;
    }

    helper_ = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, window_class.hInstance, nullptr);
    if (helper_ == nullptr) {
        error = "CreateWindowExW failed, error " + std::to_string(GetLastError()) + ".";
        return false;
    }
    return true;
}

void Win32Platform::disconnect() {
    if (helper_ != nullptr) {
        DestroyWindow(helper_);
        helper_ = nullptr;
    }
    if (class_registered_) {
        UnregisterClassW(kWindowClass, GetModuleHandleW(nullptr));
        class_registered_ = false;
    }
}

std::unique_ptr<INativeWindow> Win32Platform::createWindow(WindowController& controller) {
    return std::make_unique<Win32NativeWindow>(controller, *this);
}

// -------------------------------------------------------------------------------------------------
// Setters
// -------------------------------------------------------------------------------------------------

void Win32Platform::focusWindow(INativeWindow& window) {
    static_cast<Win32NativeWindow&>(window).activate();
}

void Win32Platform::setClipboardText(const std::string& utf8_text) {
    const std::wstring wide = utf8ToWide(utf8_text);
    const std::size_t bytes = (wide.size() + 1U) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (memory == nullptr) {
        return;
    }
    auto* target = static_cast<wchar_t*>(GlobalLock(memory));
    if (target == nullptr) {
        GlobalFree(memory);
        return;
    }
    std::copy_n(wide.c_str(), wide.size() + 1U, target);
    GlobalUnlock(memory);

    if (OpenClipboard(helper_) == 0) {
        GlobalFree(memory);
        return;
    }
    EmptyClipboard();
    // The clipboard owns the memory only if it accepts it.
    if (SetClipboardData(CF_UNICODETEXT, memory) == nullptr) {
        GlobalFree(memory);
    }
    CloseClipboard();
}

std::string Win32Platform::clipboardText() {
    if (OpenClipboard(helper_) == 0) {
        return {};
    }
    std::string text;
    if (HANDLE data = GetClipboardData(CF_UNICODETEXT)) {
        if (const auto* wide = static_cast<const wchar_t*>(GlobalLock(data))) {
            text = wideToUtf8(wide);
            GlobalUnlock(data);
        }
    }
    CloseClipboard();
    return text;
}

// -------------------------------------------------------------------------------------------------
// Getters
// -------------------------------------------------------------------------------------------------

UINT Win32Platform::dpiOf(HWND window) noexcept {
    using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
    static const auto get_dpi = systemFunction<GetDpiForWindowFn>(L"user32.dll", "GetDpiForWindow");
    const UINT dpi =
        get_dpi != nullptr ? get_dpi(window) : monitorDpi(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST));
    return dpi != 0U ? dpi : USER_DEFAULT_SCREEN_DPI;
}

void Win32Platform::frameFromClient(RECT& rect, DWORD style, DWORD ex_style, UINT dpi) noexcept {
    using AdjustFn = BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT);
    static const auto adjust_for_dpi = systemFunction<AdjustFn>(L"user32.dll", "AdjustWindowRectExForDpi");
    if (adjust_for_dpi != nullptr) {
        adjust_for_dpi(&rect, style, FALSE, ex_style, dpi);
    } else {
        AdjustWindowRectEx(&rect, style, FALSE, ex_style);
    }
}

WindowAPI Win32Platform::api() const noexcept {
    return WindowAPI::eWin32Window;
}

std::string Win32Platform::info() const {
    return "Microsoft Windows (Win32)";
}

WindowCapabilities Win32Platform::capabilities() const {
    WindowCapabilities capabilities;
    capabilities.multiple_windows = true;
    capabilities.monitors = true;
    capabilities.position = true;
    capabilities.resize = true;
    capabilities.resizable = true;
    capabilities.decorations = true;
    capabilities.hide = true;
    capabilities.minimize = true;
    capabilities.maximize = true;
    capabilities.fullscreen = true;
    capabilities.always_on_top = true;
    capabilities.transparency = true;
    capabilities.cursor = true;
    capabilities.icon = true;
    capabilities.clipboard = true;
    capabilities.text_input = true;
    return capabilities;
}

std::vector<MonitorInfo> Win32Platform::monitors() const {
    std::vector<MonitorInfo> monitors;
    EnumDisplayMonitors(nullptr, nullptr, &collectMonitor, reinterpret_cast<LPARAM>(&monitors));
    return monitors;
}

}  // namespace vne::xwin
