#pragma once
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

/**
 * @file gl_context.h
 *
 * An OpenGL context bound to one vne::xwin::Window. The window library owns no graphics context,
 * so the examples bring this one. createGlContext() picks the backend module from the window's
 * WindowAPI; only the modules of the target platform are compiled in:
 *
 *   X11, Wayland   egl/     EGL, OpenGL 3.3 core
 *   Cocoa          cocoa/   NSOpenGLContext, OpenGL 3.2 core
 *   UIKit (iOS)    uikit/   EAGL, OpenGL ES 3.0 on an overlay view
 *   Web            web/     WebGL2 (OpenGL ES 3.0)
 */

#include "vertexnova/xwin/window.h"

#include <atomic>
#include <functional>
#include <memory>
#include <thread>

namespace vne::xwin::examples {

/**
 * @brief Draws into one window.
 *
 * Destroy the context before its window: before WindowManager::removeWindow(), Window::close() or
 * WindowManager::shutdown(). A window the user closed stays valid until then.
 *
 * @warning Not thread-safe. Create, use and destroy a context on one thread. That thread may differ
 *          from the window's thread, as long as it calls only the window getters allowed there, and
 *          the main thread joins it with joinRenderThread().
 */
class IGlContext {
   public:
    virtual ~IGlContext() = default;

    IGlContext(const IGlContext&) = delete;
    IGlContext& operator=(const IGlContext&) = delete;
    IGlContext(IGlContext&&) = delete;
    IGlContext& operator=(IGlContext&&) = delete;

    /**
     * @brief Binds the context to the calling thread. Does not resize the drawable.
     * @return False when the context cannot be bound.
     */
    [[nodiscard]] virtual bool bind() = 0;

    /**
     * @brief Binds the context to the calling thread, and resizes its drawable when the window's
     *        framebuffer size changed.
     * @return False when the context cannot be bound or the drawable cannot be resized; draw
     *         nothing then.
     */
    [[nodiscard]] virtual bool makeCurrent() = 0;

    /** @brief Presents what was drawn since makeCurrent(). */
    virtual void swapBuffers() = 0;

    /**
     * @brief Turns the wait for the display refresh on or off.
     * @return False where the system decides, as in a browser or on iOS.
     */
    virtual bool setVSync(bool is_enabled) = 0;

   protected:
    IGlContext() = default;
};

/**
 * @brief Creates a context for @p window with the backend of its WindowAPI.
 * @return A context bound to the calling thread, or nullptr with the reason logged.
 */
[[nodiscard]] std::unique_ptr<IGlContext> createGlContext(std::shared_ptr<Window> window);

/**
 * @brief Returns once @p is_done() is true. Call it on the main thread to wait for a thread that
 *        uses an IGlContext.
 *
 * On Apple platforms a context may wait for the main thread to resize its drawable, so the main
 * thread keeps its run loop turning while it waits. Elsewhere this only waits.
 *
 * @param is_done Set by the render thread; read repeatedly on the calling thread.
 */
void waitForRenderThread(const std::function<bool()>& is_done);

/**
 * @brief Joins a thread that used an IGlContext. Call it on the main thread in place of
 *        std::thread::join().
 *
 * Waits with waitForRenderThread() until @p has_finished is true, then joins, so no thread is
 * created for the wait.
 *
 * @param thread The render thread.
 * @param has_finished Set by the render thread on every way out, after its GL teardown.
 */
void joinRenderThread(std::thread& thread, const std::atomic<bool>& has_finished);

}  // namespace vne::xwin::examples
