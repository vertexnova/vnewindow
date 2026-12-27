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

#include "common/gl/egl/wayland_egl_surface.h"

#include "common/example_log.h"
#include "common/gl/egl/wayland_frame_pacer.h"

#include <optional>
#include <span>
#include <utility>

#include <wayland-client.h>
#include <wayland-egl.h>

namespace vne::xwin::examples {

namespace {

/** The EGLSurface sits on a wl_egl_window that follows the window's framebuffer size. */
class WaylandEglSurface final : public IEglWindowSurface {
   public:
    WaylandEglSurface(wl_display* display, wl_surface* surface, WindowSize size) noexcept
        : display_{display}
        , surface_{surface}
        , size_{size} {}

    ~WaylandEglSurface() override {
        pacer_.reset();
        if (egl_window_ != nullptr) {
            wl_egl_window_destroy(egl_window_);
        }
    }

    WaylandEglSurface(const WaylandEglSurface&) = delete;
    WaylandEglSurface& operator=(const WaylandEglSurface&) = delete;
    WaylandEglSurface(WaylandEglSurface&&) = delete;
    WaylandEglSurface& operator=(WaylandEglSurface&&) = delete;

    [[nodiscard]] EGLenum platform() const noexcept override { return EGL_PLATFORM_WAYLAND_KHR; }
    [[nodiscard]] void* nativeDisplay() const noexcept override { return display_; }

    [[nodiscard]] std::optional<EglSurfaceChoice> createSurface(EGLDisplay display,
                                                                std::span<const EGLConfig> configs) override {
        egl_window_ = wl_egl_window_create(surface_, static_cast<int>(size_.width), static_cast<int>(size_.height));
        if (egl_window_ == nullptr) {
            VNE_LOG_ERROR << "[EGL] wl_egl_window_create failed";
            return std::nullopt;
        }
        const EGLConfig config = configs.front();
        const EGLSurface surface = eglCreatePlatformWindowSurface(display, config, egl_window_, nullptr);
        if (surface == EGL_NO_SURFACE) {
            VNE_LOG_ERROR << "[EGL] eglCreatePlatformWindowSurface failed, error " << eglGetError();
            return std::nullopt;
        }
        pacer_ = WaylandFramePacer::create(display_, surface_);
        if (!pacer_) {
            VNE_LOG_WARN << "[EGL] no frame pacing for this Wayland surface; vsync is left to EGL";
        }
        return EglSurfaceChoice{surface, config};
    }

    void followFramebufferSize(WindowSize size) override {
        if (egl_window_ == nullptr || size == size_) {
            return;
        }
        size_ = size;
        wl_egl_window_resize(egl_window_, static_cast<int>(size.width), static_cast<int>(size.height), 0, 0);
    }

    void beforeSwap() override {
        if (pacer_ && is_pacing_) {
            pacer_->pace();
        }
    }

    [[nodiscard]] bool pacesSwaps() const noexcept override { return pacer_ != nullptr; }
    void setSwapPacing(bool is_enabled) override { is_pacing_ = is_enabled; }

   private:
    wl_display* display_;
    wl_surface* surface_;
    WindowSize size_;
    wl_egl_window* egl_window_{nullptr};
    std::unique_ptr<WaylandFramePacer> pacer_;
    bool is_pacing_{true};
};

}  // namespace

std::unique_ptr<IEglWindowSurface> createWaylandEglSurface(const NativeWindowHandle& handle,
                                                           WindowSize framebuffer_size) {
    if (handle.wl_display == nullptr || handle.wl_surface == nullptr) {
        VNE_LOG_ERROR << "[EGL] the window has no Wayland display or surface";
        return nullptr;
    }
    return std::make_unique<WaylandEglSurface>(static_cast<wl_display*>(handle.wl_display),
                                               static_cast<wl_surface*>(handle.wl_surface),
                                               framebuffer_size);
}

}  // namespace vne::xwin::examples
