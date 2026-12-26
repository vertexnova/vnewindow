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

#include "common/window_painter.h"

#if defined(VNE_EXAMPLE_HAS_GL)
#include "common/gl/gl_api.h"
#include "common/gl/gl_context.h"
#endif

#include <utility>

namespace vne::xwin::examples {

#if defined(VNE_EXAMPLE_HAS_GL)

struct WindowPainter::Impl {
    std::shared_ptr<vne::xwin::Window> window;
    std::unique_ptr<GlContext> context;
};

WindowPainter::WindowPainter(std::shared_ptr<vne::xwin::Window> window)
    : impl_(std::make_unique<Impl>()) {
    impl_->context = GlContext::create(window);
    impl_->window = std::move(window);
    if (impl_->context) {
        // The loop paces the frames; waiting here for each of several windows would add up.
        impl_->context->setVSync(false);
    }
}

void WindowPainter::paint() {
    if (!impl_->context || !impl_->window->isOpen() || !impl_->context->makeCurrent()) {
        return;
    }
    const vne::xwin::WindowSize size = impl_->window->getFramebufferSize();
    glViewport(0, 0, static_cast<GLsizei>(size.width), static_cast<GLsizei>(size.height));
    glClearColor(0.10F, 0.11F, 0.13F, 1.0F);
    glClear(GL_COLOR_BUFFER_BIT);
    impl_->context->swapBuffers();
}

#else

struct WindowPainter::Impl {};

WindowPainter::WindowPainter(std::shared_ptr<vne::xwin::Window> /*window*/) {}

void WindowPainter::paint() {}

#endif

WindowPainter::~WindowPainter() = default;

}  // namespace vne::xwin::examples
