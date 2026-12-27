#pragma once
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

/**
 * @file egl_window_surface.h
 *
 * The window-system half of the EGL module. EglContext owns the display, the config choice and the
 * context; an IEglWindowSurface supplies the native display, creates the EGLSurface on its native
 * window, and does what its window system needs around a bind or a swap.
 *
 * The module is compiled with EGL_NO_X11, so EGL's headers never bring in Xlib and its macros.
 */

#include "vertexnova/xwin/xwin_types.h"

#include <optional>
#include <span>

#include <EGL/egl.h>
#include <EGL/eglext.h>

namespace vne::xwin::examples {

/** @brief A window surface and the config it was created with. */
struct EglSurfaceChoice {
    EGLSurface surface{EGL_NO_SURFACE};
    EGLConfig config{nullptr};
};

/**
 * @brief One window system's way of putting an EGLSurface on a window.
 *
 * EglContext destroys the EGLSurface before it destroys this object, and this object before the
 * EGLDisplay.
 *
 * @warning Not thread-safe. Only its EglContext uses it, on the context's thread.
 */
class IEglWindowSurface {
   public:
    virtual ~IEglWindowSurface() = default;

    IEglWindowSurface(const IEglWindowSurface&) = delete;
    IEglWindowSurface& operator=(const IEglWindowSurface&) = delete;
    IEglWindowSurface(IEglWindowSurface&&) = delete;
    IEglWindowSurface& operator=(IEglWindowSurface&&) = delete;

    /** @brief The platform for eglGetPlatformDisplay(), such as EGL_PLATFORM_X11_KHR. */
    [[nodiscard]] virtual EGLenum platform() const noexcept = 0;

    /** @brief The native display for eglGetPlatformDisplay(). */
    [[nodiscard]] virtual void* nativeDisplay() const noexcept = 0;

    /**
     * @brief Creates the window surface with one of @p configs.
     * @param display The initialized display.
     * @param configs Configs that all fit the requested color, alpha and depth sizes, best first.
     * @return std::nullopt with the reason logged.
     */
    [[nodiscard]] virtual std::optional<EglSurfaceChoice> createSurface(EGLDisplay display,
                                                                        std::span<const EGLConfig> configs) = 0;

    /** @brief Called before each bind with the window's framebuffer size. */
    virtual void followFramebufferSize(WindowSize /*size*/) {}

    /** @brief Called before each swap. */
    virtual void beforeSwap() {}

    /** @return True when the surface paces its swaps itself; EGL then keeps swap interval 0. */
    [[nodiscard]] virtual bool pacesSwaps() const noexcept { return false; }

    /** @brief Turns the surface's own pacing on or off. Called only when pacesSwaps() is true. */
    virtual void setSwapPacing(bool /*is_enabled*/) {}

   protected:
    IEglWindowSurface() = default;
};

}  // namespace vne::xwin::examples
