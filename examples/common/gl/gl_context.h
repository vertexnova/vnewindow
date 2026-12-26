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
 * OpenGL 3.3 core (Linux, through EGL) or OpenGL ES 3.0 (web, through WebGL2) for one
 * vne::xwin::Window. The window library owns no graphics context, so the examples bring this one.
 *
 * Destroy the context before the window: before WindowManager::removeWindow(), Window::close() or
 * WindowManager::shutdown(). A window the user closed stays valid until then.
 */

#include "vertexnova/xwin/window.h"

#include <memory>

namespace vne::xwin::examples {

class GlContext {
   public:
    /** @return A context that draws into the window, or nullptr with the reason logged. */
    [[nodiscard]] static std::unique_ptr<GlContext> create(std::shared_ptr<vne::xwin::Window> window);

    ~GlContext();
    GlContext(const GlContext&) = delete;
    GlContext& operator=(const GlContext&) = delete;
    GlContext(GlContext&&) = delete;
    GlContext& operator=(GlContext&&) = delete;

    /** @brief Binds to the calling thread and follows the window's framebuffer size. */
    [[nodiscard]] bool makeCurrent();
    void swapBuffers();
    /** @return False where the system decides, as in a browser. */
    bool setVSync(bool enabled);

   private:
    struct Impl;

    explicit GlContext(std::unique_ptr<Impl> impl) noexcept;

    std::unique_ptr<Impl> impl_;
};

}  // namespace vne::xwin::examples
