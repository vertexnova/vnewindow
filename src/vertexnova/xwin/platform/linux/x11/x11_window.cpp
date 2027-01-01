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

#include "platform/linux/x11/x11_window.h"

#include "platform/linux/x11/x11_platform.h"
#include "platform/linux/x11/x11_text.h"

#include "common/input_mapping_utils.h"
#include "common/window_controller.h"

#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#if VNE_XWIN_HAS_XSYNC
#include <X11/extensions/sync.h>
#endif

#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <climits>
#include <string>
#include <string_view>
#include <vector>

namespace vne::xwin {
namespace {

constexpr int kTextBufferSize = 32;
constexpr unsigned int kScrollUpButton = 4U;
constexpr unsigned int kScrollDownButton = 5U;
constexpr unsigned int kScrollLeftButton = 6U;
constexpr unsigned int kScrollRightButton = 7U;
constexpr uint32_t kMaxSide = 32767U;  // the protocol carries sizes and positions in 16 bits
constexpr unsigned long kMotifHintsDecorations = 2UL;
/** Channels of a _NET_WM_ICON pixel. */
constexpr unsigned int kAlphaShift = 24U;
constexpr unsigned int kRedShift = 16U;
constexpr unsigned int kGreenShift = 8U;
constexpr long kNetStateRemove = 0;
constexpr long kNetStateAdd = 1;
constexpr long kSourceApplication = 1;
constexpr long kEventMask = ExposureMask | KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask
                            | PointerMotionMask | StructureNotifyMask | FocusChangeMask | PropertyChangeMask;

uint32_t clampedSide(uint32_t side) noexcept {
    return std::min(side, kMaxSide);
}

}  // namespace

X11NativeWindow::X11NativeWindow(WindowController& controller, X11Platform& platform) noexcept
    : controller_(controller)
    , platform_(platform) {}

X11NativeWindow::~X11NativeWindow() {
    destroy();
}

// -------------------------------------------------------------------------------------------------
// Events
// -------------------------------------------------------------------------------------------------

void X11NativeWindow::handleEvent(XEvent& event) {
    if (!window_) {
        return;
    }
    const X11Atoms& atoms = platform_.atoms();
    switch (event.type) {
        case ClientMessage:
            if (static_cast<Atom>(event.xclient.data.l[0]) == atoms.wm_delete_window) {
                controller_.requestClose();
            } else if (static_cast<Atom>(event.xclient.data.l[0]) == atoms.net_wm_sync_request) {
                sync_value_low_ = static_cast<uint32_t>(event.xclient.data.l[2]);
                sync_value_high_ = static_cast<int32_t>(event.xclient.data.l[3]);
                is_sync_requested_ = true;
                has_sync_size_ = false;
                sync_ack_deferred_polls_ = 0;
            }
            break;
        case DestroyNotify:
            if (event.xdestroywindow.window == window_) {
                platform_.removeWindow(window_);
                window_ = 0;
                controller_.notifyDestroyed();
            }
            break;
        case ConfigureNotify: {
            const WindowSize size{static_cast<uint32_t>(event.xconfigure.width),
                                  static_cast<uint32_t>(event.xconfigure.height)};
            controller_.notifyResize(size, size);
            readPosition();
            has_sync_size_ = is_sync_requested_;
            break;
        }
        case PropertyNotify:
            if (event.xproperty.atom == atoms.net_wm_state || event.xproperty.atom == atoms.wm_state) {
                readState();
            } else if (event.xproperty.atom == atoms.net_frame_extents) {
                readPosition();
            }
            break;
        case KeyPress:
            handleKey(event.xkey, true);
            break;
        case KeyRelease:
            handleKey(event.xkey, false);
            break;
        case ButtonPress:
            handleButton(event.xbutton, true);
            break;
        case ButtonRelease:
            handleButton(event.xbutton, false);
            break;
        case MotionNotify:
            handleMotion(event.xmotion);
            break;
        case FocusIn:
            handleFocus(event.xfocus, true);
            break;
        case FocusOut:
            handleFocus(event.xfocus, false);
            break;
        default:
            break;
    }
}

void X11NativeWindow::handleKey(XKeyEvent& event, bool pressed) {
    KeySym symbol = XLookupKeysym(&event, 0);
    // Keypad keys carry their digit in the shifted column; report the digit whatever NumLock says.
    const KeySym shifted = XLookupKeysym(&event, 1);
    if ((shifted >= XK_KP_0 && shifted <= XK_KP_9) || shifted == XK_KP_Decimal) {
        symbol = shifted;
    }
    const uint8_t modifiers = controller_.mapModifiers(event.state);
    controller_.dispatchKey(controller_.mapKey(packXkbNativeKey(static_cast<std::uint32_t>(symbol))),
                            pressed,
                            modifiers);

    if (pressed) {
        std::array<char, kTextBufferSize> buffer{};
        const int length = XLookupString(&event, buffer.data(), kTextBufferSize, nullptr, nullptr);
        if (length > 0) {
            const std::string_view latin1(buffer.data(), static_cast<std::size_t>(length));
            controller_.dispatchText(utf8FromLatin1(latin1).c_str());
        }
    }
}

void X11NativeWindow::handleButton(const XButtonEvent& event, bool pressed) {
    const uint8_t modifiers = controller_.mapModifiers(event.state);
    if (event.button >= kScrollUpButton && event.button <= kScrollRightButton) {
        if (pressed) {
            const float x = event.button == kScrollLeftButton    ? 1.0F
                            : event.button == kScrollRightButton ? -1.0F
                                                                 : 0.0F;
            const float y = event.button == kScrollUpButton ? 1.0F : event.button == kScrollDownButton ? -1.0F : 0.0F;
            controller_.dispatchScroll(x, y, event.x, event.y, modifiers);
        }
        return;
    }
    controller_.dispatchMouseButton(controller_.mapButton(packX11NativeMouse(event.button)),
                                    pressed,
                                    event.x,
                                    event.y,
                                    modifiers);
}

void X11NativeWindow::handleMotion(const XMotionEvent& event) {
    const uint8_t modifiers = controller_.mapModifiers(event.state);
    if (!is_pointer_locked_) {
        controller_.dispatchMouseMove(event.x, event.y, modifiers);
        return;
    }
    // The first event the server sent after a move by centerPointer() is that move, unless the pointer was there
    // already.
    bool is_own_warp = false;
    if (is_warp_pending_ && event.serial >= warp_serial_) {
        is_warp_pending_ = false;
        is_own_warp = event.x == center_pointer_.x && event.y == center_pointer_.y;
    }
    const XPoint last = last_pointer_;
    last_pointer_ = {static_cast<short>(event.x), static_cast<short>(event.y)};
    if (!is_own_warp) {
        controller_.dispatchMouseDelta(event.x - last.x, event.y - last.y, modifiers);
    }
}

void X11NativeWindow::handleFocus(const XFocusChangeEvent& event, bool focused) {
    // Grabs by the window manager (Alt-Tab, window dragging) are not focus changes.
    if (event.mode == NotifyGrab || event.mode == NotifyUngrab || event.detail == NotifyPointer) {
        return;
    }
    updatePointerLock(focused);
    controller_.notifyFocus(focused);
}

void X11NativeWindow::readState() {
    const X11Atoms& atoms = platform_.atoms();
    const std::vector<unsigned long> states = platform_.property(window_, atoms.net_wm_state, XA_ATOM);
    const auto has = [&states](Atom atom) { return std::find(states.begin(), states.end(), atom) != states.end(); };
    const std::vector<unsigned long> wm_state = platform_.property(window_, atoms.wm_state, atoms.wm_state);

    controller_.notifyMinimized(is_mapped_
                                && (has(atoms.net_wm_state_hidden)
                                    || (!wm_state.empty() && wm_state[0] == static_cast<unsigned long>(IconicState))));

    // Act on changes only: unrelated updates (focus, stacking) must not undo a pending request.
    const bool fullscreen = has(atoms.net_wm_state_fullscreen);
    const bool maximized = has(atoms.net_wm_state_maximized_vert) && has(atoms.net_wm_state_maximized_horz);
    if (fullscreen != is_observed_fullscreen_ || maximized != is_observed_maximized_) {
        is_observed_fullscreen_ = is_fullscreen_ = fullscreen;
        is_observed_maximized_ = is_maximized_ = maximized;
        controller_.notifyMode(fullscreen ? cover_mode_ : maximized ? WindowMode::eMaximized : WindowMode::eWindowed);
        updateSizeHints();
    }
}

void X11NativeWindow::readPosition() {
    if (!is_mapped_) {
        return;  // the frame is gone while hidden, so the coordinates would be wrong
    }
    int x = 0;
    int y = 0;
    ::Window child = 0;
    XTranslateCoordinates(platform_.display(), window_, platform_.root(), 0, 0, &x, &y, &child);
    // left, right, top, bottom
    const std::vector<unsigned long> frame =
        platform_.property(window_, platform_.atoms().net_frame_extents, XA_CARDINAL);
    if (frame.size() == 4U) {
        x -= static_cast<int>(frame[0]);
        y -= static_cast<int>(frame[2]);
    }
    controller_.notifyMove({x, y});
}

void X11NativeWindow::scaleChanged() {
    controller_.notifyScale(platform_.scale());
}

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

bool X11NativeWindow::create(const WindowDescriptor& descriptor, std::string& error) {
    Display* display = platform_.display();
    const int screen = platform_.screen();

    XSetWindowAttributes attributes{};
    // No background: the server must not paint over the renderer's frames.
    attributes.background_pixmap = None;
    attributes.border_pixel = 0;
    attributes.event_mask = kEventMask;
    // Keep the old pixels while the window grows, instead of discarding them until the next frame.
    attributes.bit_gravity = NorthWestGravity;
    unsigned long mask = CWBackPixmap | CWBorderPixel | CWEventMask | CWBitGravity;

    Visual* visual = DefaultVisual(display, screen);
    int depth = DefaultDepth(display, screen);
    XVisualInfo argb{};
    if (descriptor.transparent && platform_.compositorActive()
        && XMatchVisualInfo(display, screen, kX11ArgbDepth, TrueColor, &argb) != 0) {
        visual = argb.visual;
        depth = argb.depth;
        colormap_ = XCreateColormap(display, platform_.root(), visual, AllocNone);
        attributes.colormap = colormap_;
        mask |= CWColormap;
    }

    const WindowSize size{clampedSide(descriptor.size.width), clampedSide(descriptor.size.height)};
    window_ = XCreateWindow(display,
                            platform_.root(),
                            descriptor.position.x,
                            descriptor.position.y,
                            size.width,
                            size.height,
                            0,
                            depth,
                            InputOutput,
                            visual,
                            mask,
                            &attributes);
    if (!window_) {
        error = "XCreateWindow failed.";
        return false;
    }
    platform_.addWindow(window_, this);
    should_focus_on_show_ = descriptor.focused;
    has_position_ = true;
    windowed_position_ = descriptor.position;

    createSyncCounter();
    std::array<Atom, 2> protocols{platform_.atoms().wm_delete_window, platform_.atoms().net_wm_sync_request};
    XSetWMProtocols(display, window_, protocols.data(), sync_counter_ != 0 ? 2 : 1);

    XWMHints hints{};
    hints.flags = InputHint | StateHint;
    hints.input = True;
    hints.initial_state = NormalState;
    XSetWMHints(display, window_, &hints);

    // Who the window belongs to. Without a class, taskbars and docks cannot tell applications apart.
    std::string program = program_invocation_short_name;
    XClassHint class_hint{};
    class_hint.res_name = program.data();
    class_hint.res_class = program.data();
    XSetClassHint(display, window_, &class_hint);
    const auto pid = static_cast<unsigned long>(getpid());
    platform_.setProperty(window_, platform_.atoms().net_wm_pid, XA_CARDINAL, {&pid, 1U});
    // A process id only means something together with the machine it is on.
    XSetWMProperties(display, window_, nullptr, nullptr, nullptr, 0, nullptr, nullptr, nullptr);

    setTitle(descriptor.title);
    if (!descriptor.decorated) {
        setDecorated(false);
    }

    controller_.notifyScale(platform_.scale());
    controller_.notifyResize(size, size);
    controller_.notifyMove(descriptor.position);
    updateSizeHints();
    return true;
}

void X11NativeWindow::destroy() {
    Display* display = platform_.display();
    if (!display) {
        window_ = 0;
        return;
    }
    updatePointerLock(false);
    if (window_) {
        platform_.removeWindow(window_);
        XDestroyWindow(display, window_);
        window_ = 0;
    }
#if VNE_XWIN_HAS_XSYNC
    if (sync_counter_ != 0) {
        XSyncDestroyCounter(display, sync_counter_);
        sync_counter_ = 0;
        is_sync_requested_ = false;
        has_sync_size_ = false;
    }
#endif
    if (blank_cursor_) {
        XFreeCursor(display, blank_cursor_);
        blank_cursor_ = 0;
    }
    if (colormap_) {
        XFreeColormap(display, colormap_);
        colormap_ = 0;
    }
    is_mapped_ = false;
    XFlush(display);
}

void X11NativeWindow::show() {
    if (!window_) {
        return;
    }
    Display* display = platform_.display();
    if (!should_focus_on_show_) {
        const unsigned long no_focus = 0;
        platform_.setProperty(window_, platform_.atoms().net_wm_user_time, XA_CARDINAL, {&no_focus, 1U});
    }
    XMapWindow(display, window_);
    is_mapped_ = true;
    XFlush(display);
}

void X11NativeWindow::hide() {
    if (!window_) {
        return;
    }
    updatePointerLock(false);
    is_mapped_ = false;
    XWithdrawWindow(platform_.display(), window_, platform_.screen());
    XFlush(platform_.display());
}

// -------------------------------------------------------------------------------------------------
// Setters
// -------------------------------------------------------------------------------------------------

void X11NativeWindow::setTitle(const std::string& utf8_title) {
    if (!window_ || utf8_title.size() > static_cast<std::size_t>(INT_MAX)) {
        return;
    }
    Display* display = platform_.display();
    XChangeProperty(display,
                    window_,
                    platform_.atoms().net_wm_name,
                    platform_.atoms().utf8_string,
                    kX11Format8,
                    PropModeReplace,
                    reinterpret_cast<const unsigned char*>(utf8_title.c_str()),
                    static_cast<int>(utf8_title.size()));
    XStoreName(display, window_, utf8_title.c_str());  // for window managers without EWMH
    XFlush(display);
}

void X11NativeWindow::changeState(bool add, Atom first, Atom second) {
    const X11Atoms& atoms = platform_.atoms();
    if (is_mapped_) {
        platform_.sendRootMessage(window_,
                                  atoms.net_wm_state,
                                  add ? kNetStateAdd : kNetStateRemove,
                                  static_cast<long>(first),
                                  static_cast<long>(second),
                                  kSourceApplication);
        return;
    }
    // Before mapping, the window manager reads the property instead of listening for requests.
    std::vector<unsigned long> states = platform_.property(window_, atoms.net_wm_state, XA_ATOM);
    for (const Atom atom : {first, second}) {
        if (atom == 0) {
            continue;
        }
        states.erase(std::remove(states.begin(), states.end(), atom), states.end());
        if (add) {
            states.push_back(atom);
        }
    }
    platform_.setProperty(window_, atoms.net_wm_state, XA_ATOM, states);
}

void X11NativeWindow::setMode(WindowMode mode, uint32_t monitor) {
    if (!window_) {
        return;
    }
    const X11Atoms& atoms = platform_.atoms();
    // X11 fullscreen never changes the video mode, so borderless and fullscreen are the same request.
    const bool cover = mode == WindowMode::eFullscreen || mode == WindowMode::eBorderless;
    const bool maximize = mode == WindowMode::eMaximized;

    if (cover) {
        cover_mode_ = mode;
        const std::vector<MonitorInfo> monitors =
            monitor == kCurrentMonitor ? std::vector<MonitorInfo>{} : platform_.monitors();
        if (monitor < monitors.size()) {
            if (is_fullscreen_) {
                changeState(false, atoms.net_wm_state_fullscreen);
            } else {
                windowed_position_ = controller_.position();
            }
            has_changed_monitor_ = true;
            is_fullscreen_ = true;
            updateSizeHints();
            XMoveWindow(platform_.display(),
                        window_,
                        monitors[monitor].bounds.position.x,
                        monitors[monitor].bounds.position.y);
        } else {
            is_fullscreen_ = true;
            updateSizeHints();  // a fixed-size window could not grow otherwise
        }
        changeState(true, atoms.net_wm_state_fullscreen);
    } else {
        if (is_fullscreen_) {
            changeState(false, atoms.net_wm_state_fullscreen);
            is_fullscreen_ = false;
        }
        if (is_maximized_ != maximize) {
            is_maximized_ = maximize;
            updateSizeHints();
            changeState(maximize, atoms.net_wm_state_maximized_vert, atoms.net_wm_state_maximized_horz);
        }
        if (has_changed_monitor_) {
            has_changed_monitor_ = false;
            XMoveWindow(platform_.display(), window_, windowed_position_.x, windowed_position_.y);
        }
        updateSizeHints();
    }
    XFlush(platform_.display());
    controller_.notifyMode(mode);
}

void X11NativeWindow::setPosition(int32_t x, int32_t y) {
    if (!window_) {
        return;
    }
    has_position_ = true;
    XMoveWindow(platform_.display(), window_, x, y);
    XFlush(platform_.display());
    if (!is_mapped_) {
        controller_.notifyMove({x, y});
    }
}

void X11NativeWindow::setSize(uint32_t width, uint32_t height) {
    if (!window_) {
        return;
    }
    const WindowSize size{clampedSide(width), clampedSide(height)};
    updateSizeHints(size.width, size.height);  // a fixed-size window must accept the new size first
    XResizeWindow(platform_.display(), window_, size.width, size.height);
    XFlush(platform_.display());
}

void X11NativeWindow::setLimits(const WindowLimits& limits) {
    (void)limits;  // read from the controller
    updateSizeHints();
}

void X11NativeWindow::setResizable(bool enabled) {
    (void)enabled;  // read from the controller
    updateSizeHints();
}

void X11NativeWindow::updateSizeHints() {
    const WindowSize size = controller_.size();
    updateSizeHints(size.width, size.height);
}

void X11NativeWindow::updateSizeHints(uint32_t width, uint32_t height) {
    if (!window_) {
        return;
    }
    XSizeHints hints{};
    hints.flags = PWinGravity;
    hints.win_gravity = NorthWestGravity;  // positions refer to the top-left of the frame
    if (has_position_) {
        hints.flags |= USPosition;
    }
    const WindowLimits& limits = controller_.limits();
    if (!controller_.isResizable() && !is_fullscreen_ && !is_maximized_) {
        hints.flags |= PMinSize | PMaxSize;
        hints.min_width = hints.max_width = static_cast<int>(width);
        hints.min_height = hints.max_height = static_cast<int>(height);
    } else if (!is_fullscreen_) {
        if (limits.has_min_size) {
            hints.flags |= PMinSize;
            hints.min_width = static_cast<int>(limits.min_size.width);
            hints.min_height = static_cast<int>(limits.min_size.height);
        }
        if (limits.has_max_size) {
            hints.flags |= PMaxSize;
            hints.max_width = static_cast<int>(limits.max_size.width);
            hints.max_height = static_cast<int>(limits.max_size.height);
        }
    }
    XSetWMNormalHints(platform_.display(), window_, &hints);
    XFlush(platform_.display());
}

void X11NativeWindow::setDecorated(bool decorated) {
    // flags, functions, decorations, input mode, status
    const std::array<unsigned long, 5> hints{kMotifHintsDecorations, 0UL, decorated ? 1UL : 0UL, 0UL, 0UL};
    const Atom atom = platform_.atoms().motif_wm_hints;
    platform_.setProperty(window_, atom, atom, hints);
}

void X11NativeWindow::setAlwaysOnTop(bool enabled) {
    if (window_) {
        changeState(enabled, platform_.atoms().net_wm_state_above);
        XFlush(platform_.display());
    }
}

void X11NativeWindow::setCursor(WindowCursor cursor) {
    if (!window_) {
        return;
    }
    Display* display = platform_.display();
    is_pointer_disabled_ = cursor == WindowCursor::eDisabled;
    if (cursor == WindowCursor::eNormal) {
        XUndefineCursor(display, window_);
    } else {
        if (!blank_cursor_) {
            static const char kBlank = 0;
            const Pixmap pixmap = XCreateBitmapFromData(display, window_, &kBlank, 1, 1);
            XColor black{};
            blank_cursor_ = XCreatePixmapCursor(display, pixmap, pixmap, &black, &black, 0, 0);
            XFreePixmap(display, pixmap);
        }
        XDefineCursor(display, window_, blank_cursor_);
    }
    updatePointerLock(controller_.isFocused());
    XFlush(display);
}

void X11NativeWindow::updatePointerLock(bool focused) {
    Display* display = platform_.display();
    const bool lock = is_pointer_disabled_ && focused && window_ != 0;
    if (!display || lock == is_pointer_locked_) {
        return;
    }
    is_pointer_locked_ = lock;
    if (lock) {
        ::Window root = 0;
        ::Window child = 0;
        int root_x = 0;
        int root_y = 0;
        int x = 0;
        int y = 0;
        unsigned int mask = 0;
        XQueryPointer(display, window_, &root, &child, &root_x, &root_y, &x, &y, &mask);
        saved_pointer_ = last_pointer_ = {static_cast<short>(x), static_cast<short>(y)};
        is_pointer_grabbed_ = grabPointer();
        centerPointer();
    } else {
        is_warp_pending_ = false;
        // First, because the grab keeps the pointer inside the window and its old place may be outside.
        if (is_pointer_grabbed_) {
            XUngrabPointer(display, CurrentTime);
            is_pointer_grabbed_ = false;
        }
        if (window_) {
            XWarpPointer(display, None, window_, 0, 0, 0, 0, saved_pointer_.x, saved_pointer_.y);
        }
        XFlush(display);
    }
    controller_.notifyPointerLock(lock);
}

bool X11NativeWindow::grabPointer() {
    return XGrabPointer(platform_.display(),
                        window_,
                        True,
                        ButtonPressMask | ButtonReleaseMask | PointerMotionMask,
                        GrabModeAsync,
                        GrabModeAsync,
                        window_,
                        blank_cursor_,
                        CurrentTime)
           == GrabSuccess;
}

void X11NativeWindow::centerPointer() {
    if (!is_pointer_locked_ || !window_) {
        return;
    }
    if (!is_pointer_grabbed_) {
        // The window manager may still hold the pointer when the window gets the focus.
        is_pointer_grabbed_ = grabPointer();
    }
    const WindowSize size = controller_.size();
    const XPoint center{static_cast<short>(size.width / 2U), static_cast<short>(size.height / 2U)};
    if (is_warp_pending_ || (last_pointer_.x == center.x && last_pointer_.y == center.y)) {
        return;
    }
    center_pointer_ = center;
    is_warp_pending_ = true;
    warp_serial_ = XNextRequest(platform_.display());
    XWarpPointer(platform_.display(), None, window_, 0, 0, 0, 0, center.x, center.y);
    XFlush(platform_.display());
}

void X11NativeWindow::createSyncCounter() {
#if VNE_XWIN_HAS_XSYNC
    if (!platform_.hasSyncExtension()) {
        return;
    }
    XSyncValue zero;
    XSyncIntToValue(&zero, 0);
    sync_counter_ = XSyncCreateCounter(platform_.display(), zero);
    const unsigned long counter = sync_counter_;
    platform_.setProperty(window_, platform_.atoms().net_wm_sync_request_counter, XA_CARDINAL, {&counter, 1U});
#endif
}

void X11NativeWindow::acknowledgeResize() {
#if VNE_XWIN_HAS_XSYNC
    if (!has_sync_size_ || sync_counter_ == 0) {
        return;
    }
    // Hold the answer until the renderer presented the new size: the compositor shows the window at
    // the new size as soon as it is answered. Bounded, since a window manager that waits too long
    // stops synchronizing with this window altogether.
    if (!controller_.hasPresentedCurrentSize() && ++sync_ack_deferred_polls_ < kMaxSyncAckDeferredPolls) {
        return;
    }
    sync_ack_deferred_polls_ = 0;
    XSyncValue value;
    XSyncIntsToValue(&value, sync_value_low_, sync_value_high_);
    XSyncSetCounter(platform_.display(), sync_counter_, value);
    XFlush(platform_.display());
    is_sync_requested_ = false;
    has_sync_size_ = false;
#endif
}

void X11NativeWindow::setIcon(std::span<const uint8_t> rgba, uint32_t width, uint32_t height) {
    const std::size_t pixels = static_cast<std::size_t>(width) * height;
    Display* display = platform_.display();
    const long max_items = std::max(XExtendedMaxRequestSize(display), XMaxRequestSize(display)) - 16L;
    if (!window_ || pixels + 2U > static_cast<std::size_t>(max_items)) {
        return;
    }
    std::vector<unsigned long> icon;
    icon.reserve(pixels + 2U);
    icon.push_back(width);
    icon.push_back(height);
    for (std::size_t i = 0; i < pixels * 4U; i += 4U) {
        const auto r = static_cast<unsigned long>(rgba[i]);
        const auto g = static_cast<unsigned long>(rgba[i + 1U]);
        const auto b = static_cast<unsigned long>(rgba[i + 2U]);
        const auto a = static_cast<unsigned long>(rgba[i + 3U]);
        icon.push_back((a << kAlphaShift) | (r << kRedShift) | (g << kGreenShift) | b);
    }
    platform_.setProperty(window_, platform_.atoms().net_wm_icon, XA_CARDINAL, icon);
    XFlush(display);
}

void X11NativeWindow::minimize() {
    if (window_) {
        XIconifyWindow(platform_.display(), window_, platform_.screen());
        XFlush(platform_.display());
    }
}

void X11NativeWindow::restore() {
    activate();
}

void X11NativeWindow::activate() {
    if (!window_ || !is_mapped_) {
        return;
    }
    XMapRaised(platform_.display(), window_);
    platform_.sendRootMessage(window_, platform_.atoms().net_active_window, kSourceApplication, CurrentTime);
}

// -------------------------------------------------------------------------------------------------
// Getters
// -------------------------------------------------------------------------------------------------

NativeWindowHandle X11NativeWindow::nativeHandle() const {
    NativeWindowHandle handle{};
    handle.api = WindowAPI::eX11Window;
    handle.x11_display = platform_.display();
    handle.x11_window_id = static_cast<uint32_t>(window_);
    handle.xcb_connection = platform_.xcbConnection();
    handle.xcb_window_id = static_cast<uint32_t>(window_);
    return handle;
}

}  // namespace vne::xwin
