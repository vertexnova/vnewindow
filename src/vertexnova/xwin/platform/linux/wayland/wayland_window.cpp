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

#include "platform/linux/wayland/wayland_window.h"

#include "platform/linux/wayland/wayland_platform.h"

#include "common/window_controller.h"

#include <algorithm>
#include <cerrno>
#include <cstdint>

#include <wayland-client.h>

#include "pointer-constraints-unstable-v1-client-protocol.h"
#include "xdg-shell-client-protocol.h"

namespace vne::xwin {

namespace {

/** Roundtrips to wait for the first configure before giving up on it. */
constexpr int kConfigureAttempts = 3;

int32_t toProtocol(uint32_t value) {
    return static_cast<int32_t>(std::min(value, static_cast<uint32_t>(INT32_MAX)));
}

}  // namespace

// -------------------------------------------------------------------------------------------------
// Events
// -------------------------------------------------------------------------------------------------

struct WaylandWindowListeners {
    static WaylandNativeWindow& self(void* data) { return *static_cast<WaylandNativeWindow*>(data); }

    static void surfaceEnter(void* data, wl_surface*, wl_output* output) {
        self(data).outputs_.push_back(output);
        self(data).updateScale();
    }
    static void surfaceLeave(void* data, wl_surface*, wl_output* output) {
        self(data).outputRemoved(output);
        self(data).updateScale();
    }

    static void pointerLocked(void* data, zwp_locked_pointer_v1*) { self(data).controller_.notifyPointerLock(true); }
    static void pointerUnlocked(void* data, zwp_locked_pointer_v1*) { self(data).controller_.notifyPointerLock(false); }

    static void configure(void* data, xdg_surface*, uint32_t serial) { self(data).applyConfigure(serial); }

    static void toplevelConfigure(void* data, xdg_toplevel*, int32_t width, int32_t height, wl_array* states) {
        WaylandNativeWindow& window = self(data);
        // Zero means the client chooses.
        window.pending_size_ = width > 0 && height > 0
                                   ? WindowSize{static_cast<uint32_t>(width), static_cast<uint32_t>(height)}
                                   : WindowSize{};
        window.is_pending_fullscreen_ = false;
        window.is_pending_maximized_ = false;
        window.is_pending_suspended_ = false;
        const auto* first = static_cast<const uint32_t*>(states->data);
        for (std::size_t i = 0; i < states->size / sizeof(uint32_t); ++i) {
            if (first[i] == XDG_TOPLEVEL_STATE_FULLSCREEN) {
                window.is_pending_fullscreen_ = true;
            } else if (first[i] == XDG_TOPLEVEL_STATE_MAXIMIZED) {
                window.is_pending_maximized_ = true;
            }
#if defined(XDG_TOPLEVEL_STATE_SUSPENDED_SINCE_VERSION)
            else if (first[i] == XDG_TOPLEVEL_STATE_SUSPENDED) {
                window.is_pending_suspended_ = true;
            }
#endif
        }
    }
    static void toplevelClose(void* data, xdg_toplevel*) { self(data).controller_.requestClose(); }
#if defined(XDG_TOPLEVEL_CONFIGURE_BOUNDS_SINCE_VERSION)
    static void configureBounds(void*, xdg_toplevel*, int32_t, int32_t) {}
#endif
#if defined(XDG_TOPLEVEL_WM_CAPABILITIES_SINCE_VERSION)
    static void wmCapabilities(void*, xdg_toplevel*, wl_array*) {}
#endif

    /* Value-init then assign: avoids -Wmissing-field-initializers when protocols add members. */
    static inline const wl_surface_listener s_surface_listener = [] {
        wl_surface_listener listener{};
        listener.enter = surfaceEnter;
        listener.leave = surfaceLeave;
        return listener;
    }();
    static inline const zwp_locked_pointer_v1_listener s_pointer_lock_listener = {pointerLocked, pointerUnlocked};
    static inline const xdg_surface_listener s_xdg_surface_listener = [] {
        xdg_surface_listener listener{};
        listener.configure = configure;
        return listener;
    }();
    static inline const xdg_toplevel_listener s_toplevel_listener = [] {
        xdg_toplevel_listener listener{};
        listener.configure = toplevelConfigure;
        listener.close = toplevelClose;
#if defined(XDG_TOPLEVEL_CONFIGURE_BOUNDS_SINCE_VERSION)
        listener.configure_bounds = configureBounds;
#endif
#if defined(XDG_TOPLEVEL_WM_CAPABILITIES_SINCE_VERSION)
        listener.wm_capabilities = wmCapabilities;
#endif
        return listener;
    }();
};

void WaylandNativeWindow::applyConfigure(uint32_t serial) {
    xdg_surface_ack_configure(xdg_surface_, serial);
    is_configured_ = true;

    // Act on changes only: an unrelated configure must not undo a request still on its way.
    if (is_pending_fullscreen_ != is_observed_fullscreen_ || is_pending_maximized_ != is_observed_maximized_) {
        is_observed_fullscreen_ = is_fullscreen_ = is_pending_fullscreen_;
        is_observed_maximized_ = is_maximized_ = is_pending_maximized_;
        controller_.notifyMode(is_fullscreen_  ? cover_mode_
                               : is_maximized_ ? WindowMode::eMaximized
                                               : WindowMode::eWindowed);
        updateSizeLimits();
    }
    controller_.notifyMinimized(is_pending_suspended_);

    const bool dictated = is_pending_fullscreen_ || is_pending_maximized_;
    if (pending_size_.width > 0U) {
        if (!dictated) {
            floating_size_ = pending_size_;
        }
        applySize(pending_size_);
    } else if (!dictated) {
        applySize(floating_size_);
    }
}

void WaylandNativeWindow::applySize(WindowSize size) {
    size_ = size;
    updateOpaqueRegion();
    const auto scale = static_cast<uint32_t>(scale_);
    controller_.notifyResize(size, {size.width * scale, size.height * scale});
}

void WaylandNativeWindow::updateScale() {
    if (!surface_) {
        return;
    }
    // Before the surface is on any output, stay with what it was created with.
    const int32_t scale = outputs_.empty() ? scale_ : platform_.scaleOf(outputs_);
    if (scale == scale_) {
        return;
    }
    scale_ = scale;
    wl_surface_set_buffer_scale(surface_, scale_);  // applied with the renderer's next frame
    controller_.notifyScale(static_cast<float>(scale_));
    applySize(size_);
}

void WaylandNativeWindow::outputRemoved(wl_output* output) {
    std::erase(outputs_, output);
}

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

WaylandNativeWindow::WaylandNativeWindow(WindowController& controller, WaylandPlatform& platform) noexcept
    : controller_(controller)
    , platform_(platform) {}

WaylandNativeWindow::~WaylandNativeWindow() {
    destroy();
}

bool WaylandNativeWindow::create(const WindowDescriptor& descriptor, std::string& error) {
    surface_ = wl_compositor_create_surface(platform_.compositor());
    if (!surface_) {
        error = "wl_compositor_create_surface failed.";
        return false;
    }
    wl_surface_add_listener(surface_, &WaylandWindowListeners::s_surface_listener, this);
    xdg_surface_ = xdg_wm_base_get_xdg_surface(platform_.wmBase(), surface_);
    toplevel_ = xdg_surface_ != nullptr ? xdg_surface_get_toplevel(xdg_surface_) : nullptr;
    if (!toplevel_) {
        error = "The compositor did not create a toplevel.";
        destroy();
        return false;
    }
    xdg_surface_add_listener(xdg_surface_, &WaylandWindowListeners::s_xdg_surface_listener, this);
    xdg_toplevel_add_listener(toplevel_, &WaylandWindowListeners::s_toplevel_listener, this);
    // Who the window belongs to; docks match it against an installed .desktop file for the icon.
    xdg_toplevel_set_app_id(toplevel_, program_invocation_short_name);
    platform_.addWindow(surface_, this);

    is_transparent_ = descriptor.transparent;
    setTitle(descriptor.title);
    size_ = {std::max(descriptor.size.width, 1U), std::max(descriptor.size.height, 1U)};
    floating_size_ = size_;
    scale_ = platform_.scaleOf({});
    wl_surface_set_buffer_scale(surface_, scale_);
    controller_.notifyScale(static_cast<float>(scale_));
    applySize(size_);
    return true;
}

void WaylandNativeWindow::destroy() {
    if (!surface_) {
        return;
    }
    platform_.removeWindow(surface_);
    is_pointer_disabled_ = false;
    updatePointerLock();
    if (toplevel_) {
        xdg_toplevel_destroy(toplevel_);
        toplevel_ = nullptr;
    }
    if (xdg_surface_) {
        xdg_surface_destroy(xdg_surface_);
        xdg_surface_ = nullptr;
    }
    wl_surface_destroy(surface_);
    surface_ = nullptr;
    outputs_.clear();
    is_shown_ = false;
    is_configured_ = false;
    flush();
}

void WaylandNativeWindow::show() {
    if (!surface_ || is_shown_) {
        return;
    }
    is_shown_ = true;
    // A commit without a buffer asks for the first configure. A renderer may only attach buffers
    // after that, so wait for it here.
    wl_surface_commit(surface_);
    for (int i = 0; i < kConfigureAttempts && !is_configured_; ++i) {
        if (wl_display_roundtrip(platform_.display()) < 0) {
            return;
        }
    }
}

void WaylandNativeWindow::hide() {
    // Unmapping under a renderer that is presenting is not safe (WindowCapabilities::hide).
}

// -------------------------------------------------------------------------------------------------
// Setters
// -------------------------------------------------------------------------------------------------

void WaylandNativeWindow::setTitle(const std::string& utf8_title) {
    if (toplevel_) {
        xdg_toplevel_set_title(toplevel_, utf8_title.c_str());
        flush();
    }
}

void WaylandNativeWindow::setMode(WindowMode mode, uint32_t monitor) {
    if (!toplevel_) {
        return;
    }
    if (mode == WindowMode::eFullscreen || mode == WindowMode::eBorderless) {
        cover_mode_ = mode;
        is_fullscreen_ = true;
        updateSizeLimits();  // a fixed-size window could not grow otherwise
        xdg_toplevel_set_fullscreen(toplevel_, platform_.output(monitor));
    } else {
        if (is_fullscreen_) {
            is_fullscreen_ = false;
            xdg_toplevel_unset_fullscreen(toplevel_);
        }
        const bool maximize = mode == WindowMode::eMaximized;
        if (maximize != is_maximized_) {
            is_maximized_ = maximize;
            updateSizeLimits();
            if (maximize) {
                xdg_toplevel_set_maximized(toplevel_);
            } else {
                xdg_toplevel_unset_maximized(toplevel_);
            }
        }
        updateSizeLimits();
    }
    flush();
    controller_.notifyMode(mode);
}

void WaylandNativeWindow::setPosition(int32_t /*x*/, int32_t /*y*/) {
    // Wayland clients cannot place their windows (WindowCapabilities::position).
}

void WaylandNativeWindow::setSize(uint32_t width, uint32_t height) {
    if (!toplevel_) {
        return;
    }
    floating_size_ = {width, height};
    if (!is_fullscreen_ && !is_maximized_) {
        applySize(floating_size_);
        updateSizeLimits();
        flush();
    }
}

void WaylandNativeWindow::setLimits(const WindowLimits& limits) {
    (void)limits;  // read from the controller
    updateSizeLimits();
}

void WaylandNativeWindow::setResizable(bool enabled) {
    (void)enabled;  // read from the controller
    updateSizeLimits();
}

void WaylandNativeWindow::updateSizeLimits() {
    if (!toplevel_) {
        return;
    }
    WindowSize min_size{};  // zero means no limit
    WindowSize max_size{};
    if (!is_fullscreen_ && !is_maximized_) {
        if (!controller_.isResizable()) {
            min_size = max_size = size_;
        } else {
            const WindowLimits& limits = controller_.limits();
            if (limits.has_min_size) {
                min_size = limits.min_size;
            }
            if (limits.has_max_size) {
                // A maximum below the minimum is a protocol error that would end the connection.
                max_size = {std::max(limits.max_size.width, min_size.width),
                            std::max(limits.max_size.height, min_size.height)};
            }
        }
    }
    // Applied with the renderer's next frame.
    xdg_toplevel_set_min_size(toplevel_, toProtocol(min_size.width), toProtocol(min_size.height));
    xdg_toplevel_set_max_size(toplevel_, toProtocol(max_size.width), toProtocol(max_size.height));
}

void WaylandNativeWindow::updateOpaqueRegion() {
    if (!surface_ || is_transparent_) {
        return;
    }
    // Tells the compositor that nothing behind the window shows through.
    wl_region* region = wl_compositor_create_region(platform_.compositor());
    wl_region_add(region, 0, 0, toProtocol(size_.width), toProtocol(size_.height));
    wl_surface_set_opaque_region(surface_, region);
    wl_region_destroy(region);
}

void WaylandNativeWindow::setAlwaysOnTop(bool /*enabled*/) {
    // No protocol for it (WindowCapabilities::always_on_top).
}

void WaylandNativeWindow::updatePointerLock() {
    if (pointer_lock_) {
        zwp_locked_pointer_v1_destroy(pointer_lock_);
        pointer_lock_ = nullptr;
        controller_.notifyPointerLock(false);
    }
    if (is_pointer_disabled_ && controller_.isFocused()) {
        pointer_lock_ = platform_.lockPointer(surface_);
        if (pointer_lock_) {
            zwp_locked_pointer_v1_add_listener(pointer_lock_, &WaylandWindowListeners::s_pointer_lock_listener, this);
        }
    }
}

void WaylandNativeWindow::setCursor(WindowCursor cursor) {
    if (!surface_) {
        return;
    }
    is_pointer_disabled_ = cursor == WindowCursor::eDisabled;
    updatePointerLock();
    platform_.applyCursor(*this);  // the controller already holds the new cursor
    flush();
}

void WaylandNativeWindow::setIcon(std::span<const uint8_t> /*rgba*/, uint32_t /*width*/, uint32_t /*height*/) {
    // Icons come from the desktop entry of the application (WindowCapabilities::icon).
}

void WaylandNativeWindow::minimize() {
    if (toplevel_) {
        xdg_toplevel_set_minimized(toplevel_);
        flush();
    }
}

void WaylandNativeWindow::restore() {
    // Only the user brings a minimized window back.
}

void WaylandNativeWindow::flush() {
    wl_display_flush(platform_.display());
}

// -------------------------------------------------------------------------------------------------
// Getters
// -------------------------------------------------------------------------------------------------

NativeWindowHandle WaylandNativeWindow::nativeHandle() const {
    NativeWindowHandle handle{};
    handle.api = WindowAPI::eWaylandWindow;
    handle.wl_display = platform_.display();
    handle.wl_surface = surface_;
    return handle;
}

}  // namespace vne::xwin
