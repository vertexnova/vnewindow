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

/** @file cocoa_gl_backend.h OpenGL 3.2 core through NSOpenGLContext, for Cocoa windows. */

#include "common/gl/gl_context.h"

#include "vertexnova/xwin/window.h"

#include <memory>

namespace vne::xwin::examples {

/**
 * @brief Called by createGlContext() for eCocoaWindow.
 * @return A context bound to the calling thread, or nullptr with the reason logged.
 */
[[nodiscard]] std::unique_ptr<IGlContext> createCocoaGlContext(std::shared_ptr<Window> window);

}  // namespace vne::xwin::examples
