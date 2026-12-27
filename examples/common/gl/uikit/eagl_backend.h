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

/** @file eagl_backend.h OpenGL ES 3.0 through EAGL, for UIKit windows on iOS. */

#include "common/gl/gl_context.h"

#include "vertexnova/xwin/window.h"

#include <memory>

namespace vne::xwin::examples {

/**
 * @brief Called by createGlContext() for eIosUikitWindow.
 * @return A context bound to the calling thread, or nullptr with the reason logged.
 */
[[nodiscard]] std::unique_ptr<IGlContext> createEaglContext(std::shared_ptr<Window> window);

}  // namespace vne::xwin::examples
