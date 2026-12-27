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

/** @file webgl_backend.h WebGL2 (OpenGL ES 3.0) on the canvas of a web window. */

#include "common/gl/gl_context.h"

#include "vertexnova/xwin/window.h"

#include <memory>

namespace vne::xwin::examples {

/**
 * @brief Called by createGlContext() for eWasmWindow.
 * @return A context bound to the calling thread, or nullptr with the reason logged.
 */
[[nodiscard]] std::unique_ptr<IGlContext> createWebGlContext(std::shared_ptr<Window> window);

}  // namespace vne::xwin::examples
