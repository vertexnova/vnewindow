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

#include "common/gl/uikit/eagl_backend.h"

#include "common/example_log.h"
#include "common/gl/apple/main_thread.h"
#include "common/gl/gl_api.h"
#include "common/gl/gl_info.h"

#include "vertexnova/xwin/native_window_handle.h"
#include "vertexnova/xwin/xwin_types.h"

#include <cstdint>
#include <utility>

#include <dlfcn.h>

#import <OpenGLES/EAGL.h>
#import <QuartzCore/CAEAGLLayer.h>
#import <UIKit/UIKit.h>

/** A view whose layer EAGL can draw into. */
@interface VneExampleGlesView : UIView
@end

@implementation VneExampleGlesView
+ (Class)layerClass {
    return [CAEAGLLayer class];
}
@end

namespace vne::xwin::examples {

namespace {

constexpr const char* kOpenGlesFramework = "/System/Library/Frameworks/OpenGLES.framework/OpenGLES";

void* loadGlesFunction(const char* name) {
    static void* const s_framework = dlopen(kOpenGlesFramework, RTLD_LAZY | RTLD_LOCAL);
    return s_framework != nullptr ? dlsym(s_framework, name) : nullptr;
}

/**
 * EAGL draws into an overlay view added over the window's UIView, through a framebuffer object
 * backed by the overlay's CAEAGLLayer. xwin keeps exposing its CAMetalLayer for Metal hosts; the
 * overlay goes away with the context.
 */
class EaglContext final : public IGlContext {
   public:
    explicit EaglContext(std::shared_ptr<Window> window) noexcept
        : window_{std::move(window)} {}
    ~EaglContext() override;

    EaglContext(const EaglContext&) = delete;
    EaglContext& operator=(const EaglContext&) = delete;
    EaglContext(EaglContext&&) = delete;
    EaglContext& operator=(EaglContext&&) = delete;

    /** @return False with the reason logged. */
    [[nodiscard]] bool initialize();

    [[nodiscard]] bool bind() override;
    [[nodiscard]] bool makeCurrent() override;
    void swapBuffers() override;
    bool setVSync(bool is_enabled) override;

   private:
    [[nodiscard]] bool attachOverlay();
    /** Sizes the renderbuffers to the layer. Leaves the context bound to the calling thread. */
    [[nodiscard]] bool rebuildBuffers();
    void destroyBuffers() noexcept;

    std::shared_ptr<Window> window_;
    EAGLContext* context_{nil};
    VneExampleGlesView* overlay_{nil};
    CAEAGLLayer* layer_{nil};
    GLuint framebuffer_{0U};
    GLuint color_buffer_{0U};
    GLuint depth_buffer_{0U};
    WindowSize bound_size_{};
};

EaglContext::~EaglContext() {
    if (context_ != nil) {
        if ([EAGLContext currentContext] != context_) {
            [EAGLContext setCurrentContext:context_];
        }
        destroyBuffers();
        [EAGLContext setCurrentContext:nil];
    }
    if (overlay_ != nil) {
        // The main thread may be joining this thread, so the overlay is removed later rather than waited for.
        VneExampleGlesView* overlay = overlay_;
        apple::postToMainThread([overlay] { [overlay removeFromSuperview]; });
    }
}

bool EaglContext::initialize() {
    context_ = [[EAGLContext alloc] initWithAPI:kEAGLRenderingAPIOpenGLES3];
    if (context_ == nil) {
        VNE_LOG_ERROR << "[EAGL] no OpenGL ES 3 context";
        return false;
    }
    if (![EAGLContext setCurrentContext:context_]) {
        VNE_LOG_ERROR << "[EAGL] could not bind the context";
        return false;
    }
    if (gladLoadGLES2Loader(reinterpret_cast<GLADloadproc>(loadGlesFunction)) == 0) {
        VNE_LOG_ERROR << "[EAGL] could not load OpenGL ES through glad";
        return false;
    }
    if (!attachOverlay()) {
        return false;
    }

    glGenFramebuffers(1, &framebuffer_);
    glGenRenderbuffers(1, &color_buffer_);
    glGenRenderbuffers(1, &depth_buffer_);
    if (!rebuildBuffers()) {
        return false;
    }
    logGlRenderer();
    return true;
}

bool EaglContext::bind() {
    if (context_ == nil || ![EAGLContext setCurrentContext:context_]) {
        return false;
    }
    if (framebuffer_ != 0U) {
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
    }
    return true;
}

bool EaglContext::makeCurrent() {
    if (!bind()) {
        return false;
    }
    if (window_->getFramebufferSize() != bound_size_ && !rebuildBuffers()) {
        return false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
    return true;
}

void EaglContext::swapBuffers() {
    if (context_ == nil || color_buffer_ == 0U || ![EAGLContext setCurrentContext:context_]) {
        return;
    }
    glBindRenderbuffer(GL_RENDERBUFFER, color_buffer_);
    [context_ presentRenderbuffer:GL_RENDERBUFFER];
}

bool EaglContext::setVSync(bool /*is_enabled*/) {
    // presentRenderbuffer always waits for the display.
    return false;
}

bool EaglContext::attachOverlay() {
    const NativeWindowHandle handle = window_->getNativeHandle();
    if (handle.ui_view == nullptr) {
        VNE_LOG_ERROR << "[EAGL] the window has no UIView";
        return false;
    }
    UIView* host = (__bridge UIView*)handle.ui_view;
    const auto scale = static_cast<CGFloat>(window_->getDpiScale());
    VneExampleGlesView* overlay = nil;
    apple::runOnMainThreadSync([host, scale, &overlay] {
        overlay = [[VneExampleGlesView alloc] initWithFrame:host.bounds];
        overlay.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
        overlay.userInteractionEnabled = NO;
        overlay.opaque = YES;
        auto* eagl_layer = static_cast<CAEAGLLayer*>(overlay.layer);
        eagl_layer.opaque = YES;
        eagl_layer.contentsScale = scale > 0.0 ? scale : host.contentScaleFactor;
        eagl_layer.drawableProperties =
            @{kEAGLDrawablePropertyRetainedBacking : @NO,
              kEAGLDrawablePropertyColorFormat : kEAGLColorFormatRGBA8};
        [host addSubview:overlay];
    });
    overlay_ = overlay;
    layer_ = overlay != nil ? static_cast<CAEAGLLayer*>(overlay.layer) : nil;
    return overlay_ != nil && layer_ != nil;
}

bool EaglContext::rebuildBuffers() {
    if (context_ == nil || layer_ == nil) {
        return false;
    }
    const WindowSize size = window_->getFramebufferSize();
    if (size.width == 0U || size.height == 0U) {
        return false;
    }

    // The layer storage is set on the main thread. An EAGLContext may be current on one thread at a
    // time, so this thread lets go of it for the hop, and the main thread restores what it had.
    bool is_stored = false;
    EAGLContext* context = context_;
    CAEAGLLayer* layer = layer_;
    VneExampleGlesView* overlay = overlay_;
    const auto scale = static_cast<CGFloat>(window_->getDpiScale());
    const GLuint color_buffer = color_buffer_;
    if (![NSThread isMainThread]) {
        [EAGLContext setCurrentContext:nil];
    }
    apple::runOnMainThreadSync([context, layer, overlay, scale, color_buffer, &is_stored] {
        if (overlay.superview != nil) {
            overlay.frame = overlay.superview.bounds;
        }
        layer.contentsScale = scale > 0.0 ? scale : layer.contentsScale;
        EAGLContext* previous = [EAGLContext currentContext];
        [EAGLContext setCurrentContext:context];
        glBindRenderbuffer(GL_RENDERBUFFER, color_buffer);
        is_stored = [context renderbufferStorage:GL_RENDERBUFFER fromDrawable:layer];
        [EAGLContext setCurrentContext:previous];
    });
    [EAGLContext setCurrentContext:context_];
    if (!is_stored) {
        VNE_LOG_ERROR << "[EAGL] renderbufferStorage failed";
        return false;
    }

    GLint width = 0;
    GLint height = 0;
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
    glBindRenderbuffer(GL_RENDERBUFFER, color_buffer_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color_buffer_);
    glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_WIDTH, &width);
    glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_HEIGHT, &height);
    if (width <= 0 || height <= 0) {
        width = static_cast<GLint>(size.width);
        height = static_cast<GLint>(size.height);
    }

    glBindRenderbuffer(GL_RENDERBUFFER, depth_buffer_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth_buffer_);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        VNE_LOG_ERROR << "[EAGL] the framebuffer is incomplete";
        return false;
    }
    bound_size_ = {static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height)};
    return true;
}

void EaglContext::destroyBuffers() noexcept {
    if (framebuffer_ != 0U) {
        glDeleteFramebuffers(1, &framebuffer_);
        framebuffer_ = 0U;
    }
    if (color_buffer_ != 0U) {
        glDeleteRenderbuffers(1, &color_buffer_);
        color_buffer_ = 0U;
    }
    if (depth_buffer_ != 0U) {
        glDeleteRenderbuffers(1, &depth_buffer_);
        depth_buffer_ = 0U;
    }
    bound_size_ = {};
}

}  // namespace

std::unique_ptr<IGlContext> createEaglContext(std::shared_ptr<Window> window) {
    auto context = std::make_unique<EaglContext>(std::move(window));
    if (!context->initialize()) {
        return nullptr;
    }
    return context;
}

}  // namespace vne::xwin::examples
