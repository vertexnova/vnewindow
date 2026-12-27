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

#include "common/gl/web/webgl_backend.h"

#include "common/example_log.h"
#include "common/gl/gl_info.h"

#include "vertexnova/xwin/native_window_handle.h"
#include "vertexnova/xwin/wasm_canvas_transfer.h"
#include "vertexnova/xwin/xwin_types.h"

#include <utility>

#include <emscripten/html5.h>

namespace vne::xwin::examples {

namespace {

/** A WebGL2 context on the window's canvas. The browser presents when the frame callback returns. */
class WebGlContext final : public IGlContext {
   public:
    explicit WebGlContext(std::shared_ptr<Window> window) noexcept
        : window_{std::move(window)} {}
    ~WebGlContext() override;

    WebGlContext(const WebGlContext&) = delete;
    WebGlContext& operator=(const WebGlContext&) = delete;
    WebGlContext(WebGlContext&&) = delete;
    WebGlContext& operator=(WebGlContext&&) = delete;

    /** @return False with the reason logged. */
    [[nodiscard]] bool initialize();

    [[nodiscard]] bool bind() override;
    [[nodiscard]] bool makeCurrent() override;
    void swapBuffers() override {}
    bool setVSync(bool /*is_enabled*/) override { return false; }

   private:
    std::shared_ptr<Window> window_;
    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context_{0};
    WindowSize canvas_size_{};  ///< Only kept once a worker owns the canvas
};

WebGlContext::~WebGlContext() {
    if (context_ > 0) {
        emscripten_webgl_destroy_context(context_);
    }
}

bool WebGlContext::initialize() {
    EmscriptenWebGLContextAttributes attributes{};
    emscripten_webgl_init_context_attributes(&attributes);
    attributes.majorVersion = 2;
    attributes.minorVersion = 0;
    attributes.alpha = window_->isTransparent();
    attributes.premultipliedAlpha = true;
    attributes.depth = true;
    attributes.antialias = true;

    context_ = emscripten_webgl_create_context(window_->getNativeHandle().canvas_id, &attributes);
    if (context_ <= 0) {
        VNE_LOG_ERROR << "[WebGL] no WebGL2 context, error " << static_cast<int>(context_);
        context_ = 0;
        return false;
    }
    if (!makeCurrent()) {
        VNE_LOG_ERROR << "[WebGL] could not bind the context";
        return false;
    }
    logGlRenderer();
    return true;
}

bool WebGlContext::bind() {
    return emscripten_webgl_make_context_current(context_) == EMSCRIPTEN_RESULT_SUCCESS;
}

bool WebGlContext::makeCurrent() {
    if (!bind()) {
        return false;
    }
    if (canvasControlTransferred()) {
        // The window can no longer size a canvas that a worker owns; only that worker can.
        const WindowSize size = window_->getFramebufferSize();
        if (size != canvas_size_ && size.width > 0U && size.height > 0U) {
            emscripten_set_canvas_element_size(window_->getNativeHandle().canvas_id,
                                               static_cast<int>(size.width),
                                               static_cast<int>(size.height));
            canvas_size_ = size;
        }
    }
    return true;
}

}  // namespace

std::unique_ptr<IGlContext> createWebGlContext(std::shared_ptr<Window> window) {
    auto context = std::make_unique<WebGlContext>(std::move(window));
    if (!context->initialize()) {
        return nullptr;
    }
    return context;
}

}  // namespace vne::xwin::examples
