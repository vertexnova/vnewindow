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

#include "common/clear_pass.h"

#if defined(VNE_EXAMPLE_HAS_GL)
#include "common/gl/gl_api.h"
#include "common/gl/gl_context.h"
#endif

#include <utility>

namespace vne::xwin::examples {

#if defined(VNE_EXAMPLE_HAS_GL)

struct ClearPass::Impl {
    std::shared_ptr<Window> window;
    std::unique_ptr<IGlContext> context;
    float red{0.10F};
    float green{0.11F};
    float blue{0.13F};
};

ClearPass::ClearPass(std::shared_ptr<Window> window)
    : impl_{std::make_unique<Impl>()} {
    impl_->context = createGlContext(window);
    impl_->window = std::move(window);
    if (impl_->context) {
        // The loop paces the frames; waiting here for each of several windows would add up.
        impl_->context->setVSync(false);
    }
}

void ClearPass::setColor(float red, float green, float blue) noexcept {
    impl_->red = red;
    impl_->green = green;
    impl_->blue = blue;
}

void ClearPass::render() {
    if (!impl_->context || !impl_->window->isOpen() || !impl_->context->makeCurrent()) {
        return;
    }
    const WindowSize size = impl_->window->getFramebufferSize();
    glViewport(0, 0, static_cast<GLsizei>(size.width), static_cast<GLsizei>(size.height));
    glClearColor(impl_->red, impl_->green, impl_->blue, 1.0F);
    glClear(GL_COLOR_BUFFER_BIT);
    impl_->context->swapBuffers();
}

#else

struct ClearPass::Impl {};

ClearPass::ClearPass(std::shared_ptr<Window> /*window*/) {}

void ClearPass::setColor(float /*red*/, float /*green*/, float /*blue*/) noexcept {}

void ClearPass::render() {}

#endif

ClearPass::~ClearPass() = default;

}  // namespace vne::xwin::examples
