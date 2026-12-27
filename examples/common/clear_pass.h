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
 * @file clear_pass.h
 *
 * A render pass that only clears a window's framebuffer to one color and presents it, for examples
 * that draw nothing of their own. A Wayland window only appears once a frame is presented into it.
 * Where the examples are built without OpenGL the pass does nothing.
 */

#include "vertexnova/xwin/window.h"

#include <memory>

namespace vne::xwin::examples {

/**
 * @brief Clears the framebuffer of one window and presents it, once per render().
 *
 * @warning Not thread-safe. Create, use and destroy it on the main thread, and destroy it before
 *          its window: it holds a GL context on that window.
 */
class ClearPass {
   public:
    /** @param window The window to fill. Without an OpenGL backend for it, render() does nothing. */
    explicit ClearPass(std::shared_ptr<Window> window);
    ~ClearPass();

    ClearPass(const ClearPass&) = delete;
    ClearPass& operator=(const ClearPass&) = delete;
    ClearPass(ClearPass&&) = delete;
    ClearPass& operator=(ClearPass&&) = delete;

    /** @brief The color of the next render(), each channel 0 to 1. */
    void setColor(float red, float green, float blue) noexcept;

    /** @brief Clears the window and presents it. Does nothing while the window is closed. */
    void render();

   private:
    struct Impl;

    std::unique_ptr<Impl> impl_;
};

}  // namespace vne::xwin::examples
