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

#include "common/gl/gl_context.h"

#include "common/example_log.h"

#if defined(VNE_EXAMPLE_GL_EGL)
#include "common/gl/egl/egl_backend.h"
#endif
#if defined(VNE_EXAMPLE_GL_COCOA)
#include "common/gl/cocoa/cocoa_gl_backend.h"
#endif
#if defined(VNE_EXAMPLE_GL_EAGL)
#include "common/gl/uikit/eagl_backend.h"
#endif
#if defined(VNE_EXAMPLE_GL_WEBGL)
#include "common/gl/web/webgl_backend.h"
#endif
#if defined(VNE_EXAMPLE_GL_COCOA) || defined(VNE_EXAMPLE_GL_EAGL)
#include "common/gl/apple/main_thread.h"
#endif

#include "vertexnova/xwin/window_factory.h"
#include "vertexnova/xwin/xwin_types.h"

#include <chrono>
#include <utility>

namespace vne::xwin::examples {

std::unique_ptr<IGlContext> createGlContext(std::shared_ptr<Window> window) {
    if (!window) {
        VNE_LOG_ERROR << "[GL] no window to draw into";
        return nullptr;
    }

    const WindowAPI window_api = window->getWindowAPI();
    switch (window_api) {
#if defined(VNE_EXAMPLE_GL_EGL)
        case WindowAPI::eX11Window:
        case WindowAPI::eWaylandWindow:
            return createEglContext(std::move(window));
#endif
#if defined(VNE_EXAMPLE_GL_COCOA)
        case WindowAPI::eCocoaWindow:
            return createCocoaGlContext(std::move(window));
#endif
#if defined(VNE_EXAMPLE_GL_EAGL)
        case WindowAPI::eIosUikitWindow:
            return createEaglContext(std::move(window));
#endif
#if defined(VNE_EXAMPLE_GL_WEBGL)
        case WindowAPI::eWasmWindow:
            return createWebGlContext(std::move(window));
#endif
        default:
            break;
    }
    VNE_LOG_ERROR << "[GL] this build has no OpenGL backend for " << toString(window_api) << " windows";
    return nullptr;
}

void waitForRenderThread(const std::function<bool()>& is_done) {
#if defined(VNE_EXAMPLE_GL_COCOA) || defined(VNE_EXAMPLE_GL_EAGL)
    apple::serviceMainThreadUntil(is_done);
#else
    constexpr std::chrono::milliseconds kWaitSlice{1};
    while (!is_done()) {
        std::this_thread::sleep_for(kWaitSlice);
    }
#endif
}

void joinRenderThread(std::thread& thread, const std::atomic<bool>& has_finished) {
    if (!thread.joinable()) {
        return;
    }
    waitForRenderThread([&has_finished] { return has_finished.load(std::memory_order_acquire); });
    thread.join();
}

}  // namespace vne::xwin::examples
