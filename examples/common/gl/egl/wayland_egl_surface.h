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

/** @file wayland_egl_surface.h The Wayland surface module of the EGL backend. Built only with wayland-egl. */

#include "common/gl/egl/egl_window_surface.h"

#include "vertexnova/xwin/native_window_handle.h"
#include "vertexnova/xwin/xwin_types.h"

#include <memory>

namespace vne::xwin::examples {

/**
 * @brief A window surface on a wl_surface through wl_egl_window, with vsync that cannot stall a
 *        hidden window.
 * @param framebuffer_size The window's framebuffer size when the surface is created.
 * @return nullptr with the reason logged.
 */
[[nodiscard]] std::unique_ptr<IEglWindowSurface> createWaylandEglSurface(const NativeWindowHandle& handle,
                                                                         WindowSize framebuffer_size);

}  // namespace vne::xwin::examples
