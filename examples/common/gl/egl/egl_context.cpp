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

#include "common/gl/egl/egl_backend.h"

#include "common/example_log.h"
#include "common/gl/egl/egl_window_surface.h"
#include "common/gl/gl_api.h"
#include "common/gl/gl_info.h"
#if defined(VNE_EXAMPLE_HAS_WAYLAND_EGL)
#include "common/gl/egl/wayland_egl_surface.h"
#endif
#if defined(VNE_EXAMPLE_HAS_X11_EGL)
#include "common/gl/egl/x11_egl_surface.h"
#endif

#include "vertexnova/xwin/native_window_handle.h"
#include "vertexnova/xwin/xwin_types.h"

#include <array>
#include <cstddef>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

namespace vne::xwin::examples {

namespace {

constexpr EGLint kColorChannelBits = 8;
constexpr EGLint kDepthBits = 24;
constexpr EGLint kGlMajorVersion = 3;
constexpr EGLint kGlMinorVersion = 3;

/** One EGLDisplay serves every context of the process; it is terminated with the last of them. */
class EglDisplay {
   public:
    /** @param handle An initialized display. */
    explicit EglDisplay(EGLDisplay handle) noexcept
        : handle_{handle} {}

    ~EglDisplay() {
        eglMakeCurrent(handle_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        eglTerminate(handle_);
    }

    EglDisplay(const EglDisplay&) = delete;
    EglDisplay& operator=(const EglDisplay&) = delete;
    EglDisplay(EglDisplay&&) = delete;
    EglDisplay& operator=(EglDisplay&&) = delete;

    [[nodiscard]] EGLDisplay handle() const noexcept { return handle_; }

   private:
    EGLDisplay handle_;
};

/** @return The display shared by every context, or nullptr with the reason logged. */
std::shared_ptr<EglDisplay> acquireDisplay(EGLenum platform, void* native_display) {
    static std::mutex s_mutex;
    static std::weak_ptr<EglDisplay> s_shared_display;
    const std::lock_guard<std::mutex> lock(s_mutex);
    if (auto existing = s_shared_display.lock()) {
        return existing;
    }

    const EGLDisplay handle = eglGetPlatformDisplay(platform, native_display, nullptr);
    if (handle == EGL_NO_DISPLAY || eglInitialize(handle, nullptr, nullptr) != EGL_TRUE) {
        VNE_LOG_ERROR << "[EGL] no display for this window system, error " << eglGetError();
        return nullptr;
    }
    auto display = std::make_shared<EglDisplay>(handle);
    s_shared_display = display;
    return display;
}

/** @return The window configs with 8-bit color, alpha when transparent, and a 24-bit depth buffer. */
std::vector<EGLConfig> chooseConfigs(EGLDisplay display, bool is_transparent) {
    const auto attributes = std::to_array<EGLint>({EGL_SURFACE_TYPE,
                                                   EGL_WINDOW_BIT,
                                                   EGL_RENDERABLE_TYPE,
                                                   EGL_OPENGL_BIT,
                                                   EGL_RED_SIZE,
                                                   kColorChannelBits,
                                                   EGL_GREEN_SIZE,
                                                   kColorChannelBits,
                                                   EGL_BLUE_SIZE,
                                                   kColorChannelBits,
                                                   EGL_ALPHA_SIZE,
                                                   is_transparent ? kColorChannelBits : 0,
                                                   EGL_DEPTH_SIZE,
                                                   kDepthBits,
                                                   EGL_NONE});
    EGLint count = 0;
    if (eglChooseConfig(display, attributes.data(), nullptr, 0, &count) != EGL_TRUE || count <= 0) {
        return {};
    }
    std::vector<EGLConfig> configs(static_cast<std::size_t>(count));
    eglChooseConfig(display, attributes.data(), configs.data(), count, &count);
    configs.resize(static_cast<std::size_t>(count));
    return configs;
}

/** @return The surface module of the window's system, or nullptr with the reason logged. */
std::unique_ptr<IEglWindowSurface> createWindowSurface(const Window& window) {
    const NativeWindowHandle handle = window.getNativeHandle();
    switch (handle.api) {
        case WindowAPI::eX11Window:
#if defined(VNE_EXAMPLE_HAS_X11_EGL)
            return createX11EglSurface(handle);
#else
            VNE_LOG_ERROR << "[EGL] built without X11 support";
            return nullptr;
#endif
        case WindowAPI::eWaylandWindow:
#if defined(VNE_EXAMPLE_HAS_WAYLAND_EGL)
            return createWaylandEglSurface(handle, window.getFramebufferSize());
#else
            VNE_LOG_ERROR << "[EGL] built without Wayland support (needs wayland-egl)";
            return nullptr;
#endif
        default:
            VNE_LOG_ERROR << "[EGL] unsupported window system";
            return nullptr;
    }
}

/** An OpenGL 3.3 core context on one window, through the surface module of its window system. */
class EglContext final : public IGlContext {
   public:
    EglContext(std::shared_ptr<Window> window, std::unique_ptr<IEglWindowSurface> window_surface) noexcept
        : window_{std::move(window)}
        , window_surface_{std::move(window_surface)} {}
    ~EglContext() override;

    EglContext(const EglContext&) = delete;
    EglContext& operator=(const EglContext&) = delete;
    EglContext(EglContext&&) = delete;
    EglContext& operator=(EglContext&&) = delete;

    /** @return False with the reason logged. */
    [[nodiscard]] bool initialize();

    [[nodiscard]] bool bind() override;
    [[nodiscard]] bool makeCurrent() override;
    void swapBuffers() override;
    bool setVSync(bool is_enabled) override;

   private:
    [[nodiscard]] bool createContext(EGLConfig config);

    std::shared_ptr<Window> window_;
    std::shared_ptr<EglDisplay> display_;
    std::unique_ptr<IEglWindowSurface> window_surface_;  ///< Destroyed after surface_, before display_
    EGLSurface surface_{EGL_NO_SURFACE};
    EGLContext context_{EGL_NO_CONTEXT};
};

EglContext::~EglContext() {
    if (!display_) {
        return;
    }
    const EGLDisplay display = display_->handle();
    if (context_ != EGL_NO_CONTEXT && eglGetCurrentContext() == context_) {
        eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    }
    if (surface_ != EGL_NO_SURFACE) {
        eglDestroySurface(display, surface_);
    }
    if (context_ != EGL_NO_CONTEXT) {
        eglDestroyContext(display, context_);
    }
}

bool EglContext::initialize() {
    display_ = acquireDisplay(window_surface_->platform(), window_surface_->nativeDisplay());
    if (!display_) {
        return false;
    }
    const std::vector<EGLConfig> configs = chooseConfigs(display_->handle(), window_->isTransparent());
    if (configs.empty()) {
        VNE_LOG_ERROR << "[EGL] no config with 8-bit color channels and a 24-bit depth buffer";
        return false;
    }
    const std::optional<EglSurfaceChoice> choice = window_surface_->createSurface(display_->handle(), configs);
    if (!choice) {
        return false;
    }
    surface_ = choice->surface;
    if (!createContext(choice->config)) {
        return false;
    }

    if (!makeCurrent() || gladLoadGLLoader(reinterpret_cast<GLADloadproc>(eglGetProcAddress)) == 0) {
        VNE_LOG_ERROR << "[EGL] could not bind the context and load OpenGL";
        return false;
    }
    logGlRenderer();
    // EGL starts with vsync on; set it through the same path as later changes.
    setVSync(true);
    return true;
}

bool EglContext::createContext(EGLConfig config) {
    const auto attributes = std::to_array<EGLint>({EGL_CONTEXT_MAJOR_VERSION,
                                                   kGlMajorVersion,
                                                   EGL_CONTEXT_MINOR_VERSION,
                                                   kGlMinorVersion,
                                                   EGL_CONTEXT_OPENGL_PROFILE_MASK,
                                                   EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,
                                                   EGL_NONE});
    if (eglBindAPI(EGL_OPENGL_API) != EGL_TRUE) {
        VNE_LOG_ERROR << "[EGL] desktop OpenGL is not available";
        return false;
    }
    context_ = eglCreateContext(display_->handle(), config, EGL_NO_CONTEXT, attributes.data());
    if (context_ == EGL_NO_CONTEXT) {
        VNE_LOG_ERROR << "[EGL] no OpenGL 3.3 core context, error " << eglGetError();
        return false;
    }
    return true;
}

bool EglContext::bind() {
    return eglMakeCurrent(display_->handle(), surface_, surface_, context_) == EGL_TRUE;
}

bool EglContext::makeCurrent() {
    window_surface_->followFramebufferSize(window_->getFramebufferSize());
    return bind();
}

void EglContext::swapBuffers() {
    window_surface_->beforeSwap();
    eglSwapBuffers(display_->handle(), surface_);
}

bool EglContext::setVSync(bool is_enabled) {
    EGLint interval = is_enabled ? 1 : 0;
    if (window_surface_->pacesSwaps()) {
        window_surface_->setSwapPacing(is_enabled);
        interval = 0;
    }
    return makeCurrent() && eglSwapInterval(display_->handle(), interval) == EGL_TRUE;
}

}  // namespace

std::unique_ptr<IGlContext> createEglContext(std::shared_ptr<Window> window) {
    std::unique_ptr<IEglWindowSurface> window_surface = createWindowSurface(*window);
    if (!window_surface) {
        return nullptr;
    }
    auto context = std::make_unique<EglContext>(std::move(window), std::move(window_surface));
    if (!context->initialize()) {
        return nullptr;
    }
    return context;
}

}  // namespace vne::xwin::examples
