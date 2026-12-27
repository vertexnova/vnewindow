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
 * @file cube_animation.h
 *
 * How the cube examples turn, drag and zoom the cube, so every example responds to input the same
 * way.
 */

#include <algorithm>
#include <chrono>
#include <cmath>

namespace vne::xwin::examples {

/** @brief Turn of the cube around its vertical axis when nothing drags it, in radians per second. */
inline constexpr float kSpinRadiansPerSecond = 0.6F;

/** @brief Turn of the cube per window unit the pointer drags it, in radians. */
inline constexpr float kDragRadiansPerUnit = 0.01F;

/** @brief Camera distance factor per scroll step; below 1 moves closer on a positive step. */
inline constexpr float kZoomFactorPerStep = 0.9F;

/** @brief Closest camera distance from the cube's center. */
inline constexpr float kMinDistance = 2.0F;

/** @brief Farthest camera distance from the cube's center. */
inline constexpr float kMaxDistance = 20.0F;

/** @brief Largest pitch up or down, in radians, short of looking straight along the axis. */
inline constexpr float kMaxPitch = 1.5F;

/** @brief Pause of a frame loop while its window is minimized or hidden. */
inline constexpr std::chrono::milliseconds kIdlePause{16};

/**
 * @brief Camera distance after @p scroll_steps of zoom, kept within [kMinDistance, kMaxDistance].
 */
[[nodiscard]] inline float zoomDistance(float distance, float scroll_steps) {
    return std::clamp(distance * std::pow(kZoomFactorPerStep, scroll_steps), kMinDistance, kMaxDistance);
}

/** @brief Pitch after a vertical drag of @p delta_units, kept within [lower_limit, upper_limit]. */
[[nodiscard]] inline float dragPitch(float pitch,
                                     float delta_units,
                                     float lower_limit = -kMaxPitch,
                                     float upper_limit = kMaxPitch) {
    return std::clamp(pitch + delta_units * kDragRadiansPerUnit, lower_limit, upper_limit);
}

/**
 * @brief Width of the framebuffer-edge frame in pixels: @p points scaled by the window's DPI scale,
 *        never thinner than 2 pixels.
 */
[[nodiscard]] inline float borderPixelsFor(float dpi_scale, float points = 3.0F) {
    constexpr float kMinBorderPixels = 2.0F;
    return std::max(kMinBorderPixels, std::round(points * dpi_scale));
}

}  // namespace vne::xwin::examples
