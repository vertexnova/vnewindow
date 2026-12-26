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

// GlContext through WebGL2, on the canvas of a web window.

#include "common/gl/gl_context.h"

#include "common/logging_guard.h"

#include "vertexnova/xwin/wasm_canvas_transfer.h"

#include <emscripten/html5.h>

#include <utility>

namespace vne::xwin::examples {

struct GlContext::Impl {
    std::shared_ptr<vne::xwin::Window> window;
    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context = 0;
    vne::xwin::WindowSize canvas_size;  ///< Only kept once a worker owns the canvas

    Impl() = default;
    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;

    ~Impl() {
        if (context > 0) {
            emscripten_webgl_destroy_context(context);
        }
    }
};

GlContext::GlContext(std::unique_ptr<Impl> impl) noexcept
    : impl_(std::move(impl)) {}

GlContext::~GlContext() = default;

std::unique_ptr<GlContext> GlContext::create(std::shared_ptr<vne::xwin::Window> window) {
    if (!window) {
        return nullptr;
    }
    auto impl = std::make_unique<Impl>();
    impl->window = std::move(window);

    EmscriptenWebGLContextAttributes attributes{};
    emscripten_webgl_init_context_attributes(&attributes);
    attributes.majorVersion = 2;
    attributes.minorVersion = 0;
    attributes.alpha = impl->window->isTransparent();
    attributes.premultipliedAlpha = true;
    attributes.depth = true;
    attributes.antialias = true;

    impl->context = emscripten_webgl_create_context(impl->window->getNativeHandle().canvas_id, &attributes);
    if (impl->context <= 0) {
        VNE_LOG_ERROR << "[WebGL] no WebGL2 context, error " << static_cast<int>(impl->context);
        return nullptr;
    }

    std::unique_ptr<GlContext> result(new GlContext(std::move(impl)));
    if (!result->makeCurrent()) {
        VNE_LOG_ERROR << "[WebGL] could not make the context current";
        return nullptr;
    }
    return result;
}

bool GlContext::makeCurrent() {
    if (emscripten_webgl_make_context_current(impl_->context) != EMSCRIPTEN_RESULT_SUCCESS) {
        return false;
    }
    if (vne::xwin::canvasControlTransferred()) {
        // The window may no longer size a canvas that a worker owns; only that worker can.
        const vne::xwin::WindowSize size = impl_->window->getFramebufferSize();
        if (size != impl_->canvas_size && size.width > 0U && size.height > 0U) {
            emscripten_set_canvas_element_size(impl_->window->getNativeHandle().canvas_id,
                                               static_cast<int>(size.width),
                                               static_cast<int>(size.height));
            impl_->canvas_size = size;
        }
    }
    return true;
}

void GlContext::swapBuffers() {
    // The browser presents when the frame callback returns.
}

bool GlContext::setVSync(bool /*enabled*/) {
    return false;
}

}  // namespace vne::xwin::examples
