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

/** @file gl_info.h Facts about the current OpenGL context, shared by the backend modules. */

namespace vne::xwin::examples {

/**
 * @brief Logs the renderer and version of the context current on the calling thread. A software
 *        renderer in this line explains a slow example.
 */
void logGlRenderer();

}  // namespace vne::xwin::examples
