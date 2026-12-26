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

// GlContext through EGL, for the X11 and Wayland backends.

#include "common/gl/gl_context.h"

#include "common/gl/gl_api.h"
#include "common/logging_guard.h"

#include <EGL/egl.h>
#include <EGL/eglext.h>

#if defined(VNE_EXAMPLE_HAS_X11_EGL)
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#endif

#if defined(VNE_EXAMPLE_HAS_WAYLAND_EGL)
#include <poll.h>
#include <wayland-client.h>
#include <wayland-egl.h>

#include <chrono>
#endif

#include <utility>
#include <vector>

namespace vne::xwin::examples {

namespace {

/** One EGLDisplay serves every context of the process; it is terminated with the last one. */
struct EglDisplay {
    EGLDisplay handle = EGL_NO_DISPLAY;

    EglDisplay() = default;
    EglDisplay(const EglDisplay&) = delete;
    EglDisplay& operator=(const EglDisplay&) = delete;
    EglDisplay(EglDisplay&&) = delete;
    EglDisplay& operator=(EglDisplay&&) = delete;
    ~EglDisplay() {
        if (handle != EGL_NO_DISPLAY) {
            eglMakeCurrent(handle, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            eglTerminate(handle);
        }
    }
};

std::shared_ptr<EglDisplay> acquireDisplay(EGLenum platform, void* native_display) {
    static std::weak_ptr<EglDisplay> shared;
    if (auto existing = shared.lock()) {
        return existing;
    }

    auto display = std::make_shared<EglDisplay>();
    display->handle = eglGetPlatformDisplay(platform, native_display, nullptr);
    if (display->handle == EGL_NO_DISPLAY || eglInitialize(display->handle, nullptr, nullptr) != EGL_TRUE) {
        VNE_LOG_ERROR << "[EGL] no display for this window system, error " << eglGetError();
        display->handle = EGL_NO_DISPLAY;
        return nullptr;
    }
    shared = display;
    return display;
}

std::vector<EGLConfig> chooseConfigs(EGLDisplay display, bool transparent) {
    const EGLint attributes[] = {EGL_SURFACE_TYPE,
                                 EGL_WINDOW_BIT,
                                 EGL_RENDERABLE_TYPE,
                                 EGL_OPENGL_BIT,
                                 EGL_RED_SIZE,
                                 8,
                                 EGL_GREEN_SIZE,
                                 8,
                                 EGL_BLUE_SIZE,
                                 8,
                                 EGL_ALPHA_SIZE,
                                 transparent ? 8 : 0,
                                 EGL_DEPTH_SIZE,
                                 24,
                                 EGL_NONE};
    EGLint count = 0;
    if (eglChooseConfig(display, attributes, nullptr, 0, &count) != EGL_TRUE || count <= 0) {
        return {};
    }
    std::vector<EGLConfig> configs(static_cast<std::size_t>(count));
    eglChooseConfig(display, attributes, configs.data(), count, &count);
    configs.resize(static_cast<std::size_t>(count));
    return configs;
}

#if defined(VNE_EXAMPLE_HAS_X11_EGL)

/** True if the visual stores pixels the way the window's does. */
bool sameLayout(::Display* display, VisualID id, const XWindowAttributes& window) {
    XVisualInfo wanted{};
    wanted.visualid = id;
    int count = 0;
    XVisualInfo* info = XGetVisualInfo(display, VisualIDMask, &wanted, &count);
    const bool same = count > 0 && info->depth == window.depth && info->red_mask == window.visual->red_mask
                      && info->green_mask == window.visual->green_mask && info->blue_mask == window.visual->blue_mask;
    if (info != nullptr) {
        XFree(info);
    }
    return same;
}

#endif

#if defined(VNE_EXAMPLE_HAS_WAYLAND_EGL)

/**
 * Vsync for one Wayland surface, with a limit on the wait.
 *
 * Mesa's own vsync waits for a frame callback, and a hidden or minimized window gets none: the swap
 * would then stop the whole loop, events included. So EGL stays at swap interval 0 and the wait is
 * done here, on an event queue of its own that leaves the window library's events alone.
 */
class WaylandFramePacer {
   public:
    WaylandFramePacer(wl_display* display, wl_surface* surface)
        : display_(display)
        , queue_(wl_display_create_queue(display))
        , surface_(static_cast<wl_surface*>(wl_proxy_create_wrapper(surface))) {
        wl_proxy_set_queue(reinterpret_cast<wl_proxy*>(surface_), queue_);
    }
    WaylandFramePacer(const WaylandFramePacer&) = delete;
    WaylandFramePacer& operator=(const WaylandFramePacer&) = delete;
    WaylandFramePacer(WaylandFramePacer&&) = delete;
    WaylandFramePacer& operator=(WaylandFramePacer&&) = delete;

    ~WaylandFramePacer() {
        if (callback_ != nullptr) {
            wl_callback_destroy(callback_);
        }
        wl_proxy_wrapper_destroy(surface_);
        wl_event_queue_destroy(queue_);
    }

    /** Call before the swap: waits for the previous frame and asks to be told about this one. */
    void pace() {
        waitForFrame();
        if (callback_ == nullptr) {
            callback_ = wl_surface_frame(surface_);
            wl_callback_add_listener(callback_, &kListener, this);
        }
    }

   private:
    /** Longer than any refresh interval; a hidden window draws at this pace. */
    static constexpr std::chrono::milliseconds kLongestWait{100};

    static void frameDone(void* data, wl_callback* callback, uint32_t /*time*/) {
        wl_callback_destroy(callback);
        static_cast<WaylandFramePacer*>(data)->callback_ = nullptr;
    }
    static constexpr wl_callback_listener kListener{&WaylandFramePacer::frameDone};

    void waitForFrame() {
        using std::chrono::steady_clock;
        const auto deadline = steady_clock::now() + kLongestWait;
        while (callback_ != nullptr) {
            if (wl_display_prepare_read_queue(display_, queue_) != 0) {
                if (wl_display_dispatch_queue_pending(display_, queue_) < 0) {
                    return;
                }
                continue;
            }
            wl_display_flush(display_);
            const auto left =
                std::chrono::duration_cast<std::chrono::milliseconds>(deadline - steady_clock::now()).count();
            pollfd descriptor{wl_display_get_fd(display_), POLLIN, 0};
            if (left <= 0 || poll(&descriptor, 1, static_cast<int>(left)) <= 0) {
                wl_display_cancel_read(display_);
                return;
            }
            if (wl_display_read_events(display_) < 0 || wl_display_dispatch_queue_pending(display_, queue_) < 0) {
                return;
            }
        }
    }

    wl_display* display_;
    wl_event_queue* queue_;
    wl_surface* surface_;  ///< Wrapper of the window's surface, so callbacks land in queue_.
    wl_callback* callback_ = nullptr;
};

#endif

}  // namespace

struct GlContext::Impl {
    std::shared_ptr<vne::xwin::Window> window;
    std::shared_ptr<EglDisplay> display;
    EGLSurface surface = EGL_NO_SURFACE;
    EGLContext context = EGL_NO_CONTEXT;
#if defined(VNE_EXAMPLE_HAS_WAYLAND_EGL)
    wl_egl_window* wayland_window = nullptr;
    vne::xwin::WindowSize wayland_size;
    std::unique_ptr<WaylandFramePacer> pacer;
    bool is_vsync_on = true;
#endif

    Impl() = default;
    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;
    Impl(Impl&&) = delete;
    Impl& operator=(Impl&&) = delete;

    ~Impl() {
#if defined(VNE_EXAMPLE_HAS_WAYLAND_EGL)
        pacer.reset();
#endif
        if (display) {
            if (context != EGL_NO_CONTEXT && eglGetCurrentContext() == context) {
                eglMakeCurrent(display->handle, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            }
            if (surface != EGL_NO_SURFACE) {
                eglDestroySurface(display->handle, surface);
            }
            if (context != EGL_NO_CONTEXT) {
                eglDestroyContext(display->handle, context);
            }
        }
#if defined(VNE_EXAMPLE_HAS_WAYLAND_EGL)
        if (wayland_window != nullptr) {
            wl_egl_window_destroy(wayland_window);
        }
#endif
    }

    bool createX11Surface(const vne::xwin::NativeWindowHandle& handle);
    bool createWaylandSurface(const vne::xwin::NativeWindowHandle& handle);
    bool createContext(EGLConfig config);
};

bool GlContext::Impl::createX11Surface(const vne::xwin::NativeWindowHandle& handle) {
#if defined(VNE_EXAMPLE_HAS_X11_EGL)
    auto* x_display = static_cast<::Display*>(handle.x11_display);
    ::Window x_window = handle.x11_window_id;

    display = acquireDisplay(EGL_PLATFORM_X11_KHR, x_display);
    if (!display) {
        return false;
    }

    // A window surface only works with a config of the window's own visual.
    XWindowAttributes attributes{};
    if (XGetWindowAttributes(x_display, x_window, &attributes) == 0) {
        VNE_LOG_ERROR << "[EGL] XGetWindowAttributes failed";
        return false;
    }
    const VisualID visual = XVisualIDFromVisual(attributes.visual);
    const std::vector<EGLConfig> configs = chooseConfigs(display->handle, window->isTransparent());
    // The exact visual first. NVIDIA has no config with alpha for some 32-bit visuals, but accepts one
    // made for another visual of the same layout, so those are tried next.
    for (const bool exact : {true, false}) {
        for (EGLConfig config : configs) {
            EGLint config_visual = 0;
            eglGetConfigAttrib(display->handle, config, EGL_NATIVE_VISUAL_ID, &config_visual);
            const auto id = static_cast<VisualID>(config_visual);
            if (exact ? id != visual : !sameLayout(x_display, id, attributes)) {
                continue;
            }
            surface = eglCreatePlatformWindowSurface(display->handle, config, &x_window, nullptr);
            if (surface != EGL_NO_SURFACE) {
                return createContext(config);
            }
            eglGetError();  // refused; clear it and try the next one
        }
    }
    VNE_LOG_ERROR << "[EGL] no config fits the window's visual " << visual;
    return false;
#else
    (void)handle;
    VNE_LOG_ERROR << "[EGL] built without X11 support";
    return false;
#endif
}

bool GlContext::Impl::createWaylandSurface(const vne::xwin::NativeWindowHandle& handle) {
#if defined(VNE_EXAMPLE_HAS_WAYLAND_EGL)
    display = acquireDisplay(EGL_PLATFORM_WAYLAND_KHR, handle.wl_display);
    if (!display) {
        return false;
    }
    const std::vector<EGLConfig> configs = chooseConfigs(display->handle, window->isTransparent());
    if (configs.empty()) {
        VNE_LOG_ERROR << "[EGL] no usable config";
        return false;
    }
    wayland_size = window->getFramebufferSize();
    wayland_window = wl_egl_window_create(static_cast<wl_surface*>(handle.wl_surface),
                                          static_cast<int>(wayland_size.width),
                                          static_cast<int>(wayland_size.height));
    if (wayland_window == nullptr) {
        VNE_LOG_ERROR << "[EGL] wl_egl_window_create failed";
        return false;
    }
    surface = eglCreatePlatformWindowSurface(display->handle, configs.front(), wayland_window, nullptr);
    if (surface == EGL_NO_SURFACE) {
        VNE_LOG_ERROR << "[EGL] eglCreatePlatformWindowSurface failed, error " << eglGetError();
        return false;
    }
    pacer = std::make_unique<WaylandFramePacer>(static_cast<wl_display*>(handle.wl_display),
                                                static_cast<wl_surface*>(handle.wl_surface));
    return createContext(configs.front());
#else
    (void)handle;
    VNE_LOG_ERROR << "[EGL] built without Wayland support (needs wayland-egl)";
    return false;
#endif
}

bool GlContext::Impl::createContext(EGLConfig config) {
    const EGLint attributes[] = {EGL_CONTEXT_MAJOR_VERSION,
                                 3,
                                 EGL_CONTEXT_MINOR_VERSION,
                                 3,
                                 EGL_CONTEXT_OPENGL_PROFILE_MASK,
                                 EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,
                                 EGL_NONE};
    if (eglBindAPI(EGL_OPENGL_API) != EGL_TRUE) {
        VNE_LOG_ERROR << "[EGL] desktop OpenGL is not available";
        return false;
    }
    context = eglCreateContext(display->handle, config, EGL_NO_CONTEXT, attributes);
    if (context == EGL_NO_CONTEXT) {
        VNE_LOG_ERROR << "[EGL] no OpenGL 3.3 core context, error " << eglGetError();
        return false;
    }
    return true;
}

GlContext::GlContext(std::unique_ptr<Impl> impl) noexcept
    : impl_(std::move(impl)) {}

GlContext::~GlContext() = default;

std::unique_ptr<GlContext> GlContext::create(std::shared_ptr<vne::xwin::Window> window) {
    if (!window) {
        return nullptr;
    }
    auto impl = std::make_unique<Impl>();
    impl->window = std::move(window);

    const vne::xwin::NativeWindowHandle handle = impl->window->getNativeHandle();
    bool is_created = false;
    if (handle.api == vne::xwin::WindowAPI::eX11Window) {
        is_created = impl->createX11Surface(handle);
    } else if (handle.api == vne::xwin::WindowAPI::eWaylandWindow) {
        is_created = impl->createWaylandSurface(handle);
    } else {
        VNE_LOG_ERROR << "[EGL] unsupported window system";
    }
    if (!is_created) {
        return nullptr;
    }

    std::unique_ptr<GlContext> result(new GlContext(std::move(impl)));
    if (!result->makeCurrent() || gladLoadGLLoader(reinterpret_cast<GLADloadproc>(eglGetProcAddress)) == 0) {
        VNE_LOG_ERROR << "[EGL] could not make the context current and load OpenGL";
        return nullptr;
    }
    // Which GPU: a software renderer here explains a slow example.
    VNE_LOG_INFO << "[GL] " << reinterpret_cast<const char*>(glGetString(GL_RENDERER)) << " | "
                 << reinterpret_cast<const char*>(glGetString(GL_VERSION));
    // EGL starts with vsync on; set it through the same path as later changes.
    result->setVSync(true);
    return result;
}

bool GlContext::makeCurrent() {
#if defined(VNE_EXAMPLE_HAS_WAYLAND_EGL)
    if (impl_->wayland_window != nullptr) {
        const vne::xwin::WindowSize size = impl_->window->getFramebufferSize();
        if (size != impl_->wayland_size) {
            impl_->wayland_size = size;
            wl_egl_window_resize(impl_->wayland_window,
                                 static_cast<int>(size.width),
                                 static_cast<int>(size.height),
                                 0,
                                 0);
        }
    }
#endif
    return eglMakeCurrent(impl_->display->handle, impl_->surface, impl_->surface, impl_->context) == EGL_TRUE;
}

void GlContext::swapBuffers() {
#if defined(VNE_EXAMPLE_HAS_WAYLAND_EGL)
    if (impl_->pacer && impl_->is_vsync_on) {
        impl_->pacer->pace();
    }
#endif
    eglSwapBuffers(impl_->display->handle, impl_->surface);
}

bool GlContext::setVSync(bool enabled) {
    int interval = enabled ? 1 : 0;
#if defined(VNE_EXAMPLE_HAS_WAYLAND_EGL)
    if (impl_->pacer) {
        impl_->is_vsync_on = enabled;
        interval = 0;
    }
#endif
    return makeCurrent() && eglSwapInterval(impl_->display->handle, interval) == EGL_TRUE;
}

}  // namespace vne::xwin::examples
