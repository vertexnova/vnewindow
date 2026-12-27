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
 * @file gl_api.h
 *
 * The OpenGL or OpenGL ES declarations of the platform, and the GLSL version that goes with them:
 * OpenGL ES 3.0 on the web and iOS, desktop OpenGL 3.3 core (3.2 on macOS) elsewhere.
 */

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#if defined(__EMSCRIPTEN__)
#include <GLES3/gl3.h>
#elif defined(__APPLE__) && TARGET_OS_IPHONE
#include <glad/glad_es3.h>
#else
#include <glad/glad.h>
#endif

namespace vne::xwin::examples {

#if defined(__EMSCRIPTEN__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
/** @brief The first lines of every shader: GLSL ES 3.00 with a default float precision. */
inline constexpr const char* kGlslHeader = "#version 300 es\nprecision mediump float;\n";
#else
/** @brief The first line of every shader: GLSL 3.30 core, which macOS's 3.2 core context also accepts. */
inline constexpr const char* kGlslHeader = "#version 330 core\n";
#endif

}  // namespace vne::xwin::examples
