/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   December 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

#include "common/gl/egl/x11_egl_surface.h"

#include "common/example_log.h"

#include <optional>
#include <span>

// Last: Xlib defines macros such as None, Bool and Status that clash with names in other headers.
#include <X11/Xlib.h>
#include <X11/Xutil.h>

namespace vne::xwin::examples {

namespace {

/** True if the visual stores pixels the way the window's own visual does. */
bool hasSameLayout(::Display* display, VisualID visual_id, const XWindowAttributes& window) {
    XVisualInfo wanted{};
    wanted.visualid = visual_id;
    int count = 0;
    XVisualInfo* info = XGetVisualInfo(display, VisualIDMask, &wanted, &count);
    const bool is_same = count > 0 && info != nullptr && info->depth == window.depth
                         && info->red_mask == window.visual->red_mask && info->green_mask == window.visual->green_mask
                         && info->blue_mask == window.visual->blue_mask;
    if (info != nullptr) {
        XFree(info);
    }
    return is_same;
}

class X11EglSurface final : public IEglWindowSurface {
   public:
    X11EglSurface(::Display* display, ::Window window) noexcept
        : display_{display}
        , window_{window} {}

    [[nodiscard]] EGLenum platform() const noexcept override { return EGL_PLATFORM_X11_KHR; }
    [[nodiscard]] void* nativeDisplay() const noexcept override { return display_; }

    [[nodiscard]] std::optional<EglSurfaceChoice> createSurface(EGLDisplay display,
                                                                std::span<const EGLConfig> configs) override {
        // A window surface only works with a config of the window's own visual.
        XWindowAttributes attributes{};
        if (XGetWindowAttributes(display_, window_, &attributes) == 0) {
            VNE_LOG_ERROR << "[EGL] XGetWindowAttributes failed";
            return std::nullopt;
        }
        const VisualID visual = XVisualIDFromVisual(attributes.visual);
        // The exact visual first. NVIDIA has no config with alpha for some 32-bit visuals, but accepts
        // one of another visual with the same layout, so those are tried next.
        for (const bool is_exact : {true, false}) {
            for (const EGLConfig config : configs) {
                EGLint config_visual = 0;
                eglGetConfigAttrib(display, config, EGL_NATIVE_VISUAL_ID, &config_visual);
                const auto id = static_cast<VisualID>(config_visual);
                const bool is_match = is_exact ? id == visual : hasSameLayout(display_, id, attributes);
                if (!is_match) {
                    continue;
                }
                const EGLSurface surface = eglCreatePlatformWindowSurface(display, config, &window_, nullptr);
                if (surface != EGL_NO_SURFACE) {
                    return EglSurfaceChoice{surface, config};
                }
                eglGetError();  // refused; clear the error and try the next config
            }
        }
        VNE_LOG_ERROR << "[EGL] no config fits the window's visual " << visual;
        return std::nullopt;
    }

   private:
    ::Display* display_;
    ::Window window_;
};

}  // namespace

std::unique_ptr<IEglWindowSurface> createX11EglSurface(const NativeWindowHandle& handle) {
    if (handle.x11_display == nullptr || handle.x11_window_id == 0U) {
        VNE_LOG_ERROR << "[EGL] the window has no X11 display or window id";
        return nullptr;
    }
    return std::make_unique<X11EglSurface>(static_cast<::Display*>(handle.x11_display),
                                           static_cast<::Window>(handle.x11_window_id));
}

}  // namespace vne::xwin::examples
