#pragma once
/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   April 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

/** @file monitor_info.h Geometry, scale and refresh rate of one display. */

#include "vertexnova/xwin/xwin_types.h"

#include <cstdint>
#include <string>

namespace vne::xwin {

/** @brief Stands for "the monitor the window is on" wherever a monitor index is accepted. */
inline constexpr uint32_t kCurrentMonitor = 0xFFFFFFFFU;

/** @brief One connected display. Bounds use the same coordinates as window size and position. */
struct MonitorInfo {
    std::string name;
    WindowBounds bounds;
    WindowBounds work_area;  ///< Bounds without task bars, docks and panels
    float dpi_scale = 1.0F;
    bool is_primary = false;
    uint32_t index = 0;  ///< Position in WindowManager::getMonitors()
    uint32_t refresh_rate_hz = 0;
};

}  // namespace vne::xwin
