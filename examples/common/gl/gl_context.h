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
     * @brief Binds the context to the calling thread, and resizes its drawable when the window's
     *        framebuffer size changed.
     * @return False when the context cannot be bound; draw nothing then.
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
 * @brief Joins a thread that used an IGlContext. Call it on the main thread in place of
 *        std::thread::join().
 *
 * On Apple platforms a context may wait for the main thread to resize its drawable, so the main
 * thread keeps its run loop turning until the thread ends. Elsewhere this is a plain join().
 */
void joinRenderThread(std::thread& thread);

}  // namespace vne::xwin::examples
