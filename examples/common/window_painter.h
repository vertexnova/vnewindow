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
 * @file window_painter.h
 *
 * Fills a window with a plain color, for examples that draw nothing of their own. A Wayland window
 * only appears once something is drawn into it. Where the examples are built without OpenGL this
 * does nothing.
 */

#include "vertexnova/xwin/window.h"

#include <memory>

namespace vne::xwin::examples {

class WindowPainter {
   public:
    explicit WindowPainter(std::shared_ptr<vne::xwin::Window> window);
    /** Releases the surface, so destroy it before the window. */
    ~WindowPainter();

    WindowPainter(const WindowPainter&) = delete;
    WindowPainter& operator=(const WindowPainter&) = delete;
    WindowPainter(WindowPainter&&) = delete;
    WindowPainter& operator=(WindowPainter&&) = delete;

    /** The color of the next paint(), each channel 0 to 1. */
    void setColor(float red, float green, float blue);
    void paint();

   private:
    struct Impl;

    std::unique_ptr<Impl> impl_;
};

}  // namespace vne::xwin::examples
