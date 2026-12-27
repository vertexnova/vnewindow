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

/** @file x11_egl_surface.h The X11 surface module of the EGL backend. Built only with X11. */

#include "common/gl/egl/egl_window_surface.h"

#include "vertexnova/xwin/native_window_handle.h"

#include <memory>

namespace vne::xwin::examples {

/**
 * @brief A window surface on an X11 window, with a config of the window's own visual.
 * @return nullptr with the reason logged.
 */
[[nodiscard]] std::unique_ptr<IEglWindowSurface> createX11EglSurface(const NativeWindowHandle& handle);

}  // namespace vne::xwin::examples
