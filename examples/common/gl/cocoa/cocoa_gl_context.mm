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

#include "common/gl/cocoa/cocoa_gl_backend.h"

#include "common/example_log.h"
#include "common/gl/apple/main_thread.h"
#include "common/gl/gl_api.h"
#include "common/gl/gl_info.h"

#include "vertexnova/xwin/native_window_handle.h"
#include "vertexnova/xwin/xwin_types.h"

#include <array>
#include <utility>

#include <dlfcn.h>

#import <Cocoa/Cocoa.h>
#import <OpenGL/OpenGL.h>

namespace vne::xwin::examples {

namespace {

constexpr const char* kOpenGlFramework = "/System/Library/Frameworks/OpenGL.framework/OpenGL";

void* loadGlFunction(const char* name) {
    static void* const s_framework = dlopen(kOpenGlFramework, RTLD_LAZY | RTLD_LOCAL);
    return s_framework != nullptr ? dlsym(s_framework, name) : nullptr;
}

/**
 * NSOpenGLContext on the window's NSView. xwin keeps owning the view; Metal hosts that never create
 * this context keep attaching their own CAMetalLayer.
 *
 * makeCurrent() takes the CGL lock and swapBuffers() releases it: AppKit's update, which resizes
 * the drawable on the main thread, takes the same lock. A thread that binds the context therefore
 * holds the lock from makeCurrent() until swapBuffers().
 */
class CocoaGlContext final : public IGlContext {
   public:
    explicit CocoaGlContext(std::shared_ptr<Window> window) noexcept
        : window_{std::move(window)} {}
    ~CocoaGlContext() override;

    CocoaGlContext(const CocoaGlContext&) = delete;
    CocoaGlContext& operator=(const CocoaGlContext&) = delete;
    CocoaGlContext(CocoaGlContext&&) = delete;
    CocoaGlContext& operator=(CocoaGlContext&&) = delete;

    /** @return False with the reason logged. */
    [[nodiscard]] bool initialize();

    [[nodiscard]] bool bind() override;
    [[nodiscard]] bool makeCurrent() override;
    void swapBuffers() override;
    bool setVSync(bool is_enabled) override;

   private:
    [[nodiscard]] bool bindView();
    void releaseCurrent() noexcept;

    std::shared_ptr<Window> window_;
    NSOpenGLContext* context_{nil};
    NSOpenGLPixelFormat* pixel_format_{nil};
    NSView* view_{nil};
    WindowSize bound_size_{};
    bool is_locked_{false};
};

CocoaGlContext::~CocoaGlContext() {
    if (context_ == nil) {
        return;
    }
    releaseCurrent();
    // The main thread may be joining this thread, so the view is detached later rather than waited for.
    NSOpenGLContext* context = context_;
    apple::postToMainThread([context] { [context clearDrawable]; });
}

bool CocoaGlContext::initialize() {
    const NativeWindowHandle handle = window_->getNativeHandle();
    if (handle.ns_view == nullptr) {
        VNE_LOG_ERROR << "[Cocoa GL] the window has no NSView";
        return false;
    }
    view_ = (__bridge NSView*)handle.ns_view;

    const std::array<NSOpenGLPixelFormatAttribute, 11> attributes{NSOpenGLPFAAccelerated,
                                                                  NSOpenGLPFADoubleBuffer,
                                                                  NSOpenGLPFAOpenGLProfile,
                                                                  NSOpenGLProfileVersion3_2Core,
                                                                  NSOpenGLPFAColorSize,
                                                                  24,
                                                                  NSOpenGLPFAAlphaSize,
                                                                  8,
                                                                  NSOpenGLPFADepthSize,
                                                                  24,
                                                                  0};
    pixel_format_ = [[NSOpenGLPixelFormat alloc] initWithAttributes:attributes.data()];
    if (pixel_format_ == nil) {
        VNE_LOG_ERROR << "[Cocoa GL] no OpenGL 3.2 core pixel format";
        return false;
    }

    context_ = [[NSOpenGLContext alloc] initWithFormat:pixel_format_ shareContext:nil];
    if (context_ == nil) {
        VNE_LOG_ERROR << "[Cocoa GL] no NSOpenGLContext";
        return false;
    }

    if (window_->isTransparent()) {
        const GLint opacity = 0;
        [context_ setValues:&opacity forParameter:NSOpenGLContextParameterSurfaceOpacity];
    }

    if (!makeCurrent() || gladLoadGLLoader(reinterpret_cast<GLADloadproc>(loadGlFunction)) == 0) {
        VNE_LOG_ERROR << "[Cocoa GL] could not bind the context and load OpenGL";
        return false;
    }
    logGlRenderer();
    setVSync(true);
    return true;
}

bool CocoaGlContext::bind() {
    if (context_ == nil) {
        return false;
    }
    if ([context_ view] == nil && !bindView()) {
        VNE_LOG_ERROR << "[Cocoa GL] the NSView is not in a window yet";
        return false;
    }
    if ([NSOpenGLContext currentContext] != context_) {
        releaseCurrent();
        CGLLockContext(static_cast<CGLContextObj>([context_ CGLContextObj]));
        is_locked_ = true;
        [context_ makeCurrentContext];
    }
    return [NSOpenGLContext currentContext] == context_;
}

bool CocoaGlContext::makeCurrent() {
    if (context_ == nil) {
        return false;
    }
    if ([context_ view] == nil && !bindView()) {
        VNE_LOG_ERROR << "[Cocoa GL] the NSView is not in a window yet";
        return false;
    }

    const WindowSize size = window_->getFramebufferSize();
    if (size != bound_size_) {
        // update runs on the main thread once the context has a view, and it takes the CGL lock.
        releaseCurrent();
        NSOpenGLContext* context = context_;
        apple::runOnMainThreadSync([context] { [context update]; });
        bound_size_ = size;
    }
    return bind();
}

void CocoaGlContext::swapBuffers() {
    if (context_ == nil) {
        return;
    }
    [context_ flushBuffer];
    releaseCurrent();
}

bool CocoaGlContext::setVSync(bool is_enabled) {
    if (!makeCurrent()) {
        return false;
    }
    const GLint interval = is_enabled ? 1 : 0;
    [context_ setValues:&interval forParameter:NSOpenGLContextParameterSwapInterval];
    return true;
}

bool CocoaGlContext::bindView() {
    if (view_ == nil) {
        return false;
    }
    bool is_bound = false;
    NSOpenGLContext* context = context_;
    NSView* view = view_;
    const bool is_transparent = window_->isTransparent();
    apple::runOnMainThreadSync([context, view, is_transparent, &is_bound] {
        view.wantsBestResolutionOpenGLSurface = YES;
        if (is_transparent) {
            view.wantsLayer = YES;
            view.layer.opaque = NO;
        }
        if (view.window != nil) {
            [context setView:view];
            [context update];
            is_bound = true;
        }
    });
    return is_bound;
}

void CocoaGlContext::releaseCurrent() noexcept {
    if ([NSOpenGLContext currentContext] == context_) {
        [NSOpenGLContext clearCurrentContext];
    }
    if (is_locked_) {
        CGLUnlockContext(static_cast<CGLContextObj>([context_ CGLContextObj]));
        is_locked_ = false;
    }
}

}  // namespace

std::unique_ptr<IGlContext> createCocoaGlContext(std::shared_ptr<Window> window) {
    auto context = std::make_unique<CocoaGlContext>(std::move(window));
    if (!context->initialize()) {
        return nullptr;
    }
    return context;
}

}  // namespace vne::xwin::examples
