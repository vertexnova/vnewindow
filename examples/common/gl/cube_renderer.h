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
 * @file cube_renderer.h
 *
 * A colored cube, a frame along the framebuffer edge and a marker under the pointer. The frame and
 * the marker make window-system mistakes visible: a wrong framebuffer size cuts the frame off, and
 * a wrong coordinate or DPI scale moves the marker away from the pointer.
 */

#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/xwin_types.h"

#include <cstdint>
#include <memory>
#include <optional>

namespace vne::xwin::examples {

struct CubeFrame {
    float yaw = 0.0F;       ///< Radians around the vertical axis
    float pitch = 0.4F;     ///< Radians around the horizontal axis
    float distance = 4.0F;  ///< Camera distance from the cube's center

    float clear_red = 0.10F;
    float clear_green = 0.11F;
    float clear_blue = 0.13F;
    float clear_alpha = 1.0F;  ///< Below 1 shows the desktop through a transparent window

    float border_pixels = 0.0F;  ///< Width of the frame along the edge; 0 draws none
    struct Point {
        float x = 0.0F;
        float y = 0.0F;
    };
    std::optional<Point> marker;  ///< Framebuffer pixels from the top-left corner
};

/** A part of the framebuffer, in pixels from the top-left corner. */
struct PaneArea {
    uint32_t x = 0U;
    uint32_t y = 0U;
    uint32_t width = 0U;
    uint32_t height = 0U;
};

/** @brief Created, used and destroyed with its GlContext current. */
class CubeRenderer {
   public:
    /** @return nullptr with the reason logged. */
    [[nodiscard]] static std::unique_ptr<CubeRenderer> create();

    ~CubeRenderer();
    CubeRenderer(const CubeRenderer&) = delete;
    CubeRenderer& operator=(const CubeRenderer&) = delete;
    CubeRenderer(CubeRenderer&&) = delete;
    CubeRenderer& operator=(CubeRenderer&&) = delete;

    void draw(vne::xwin::WindowSize framebuffer, const CubeFrame& frame);

    /** Fills the whole framebuffer black. */
    void clear(vne::xwin::WindowSize framebuffer);

    /** Draws into @p area only; the frame and the marker are relative to it. */
    void draw(vne::xwin::WindowSize framebuffer, const PaneArea& area, const CubeFrame& frame);

   private:
    CubeRenderer() = default;

    void drawRect(vne::xwin::WindowSize framebuffer, float x, float y, float width, float height);

    unsigned int program_ = 0U;
    int transform_location_ = -1;
    unsigned int cube_array_ = 0U;
    unsigned int cube_buffer_ = 0U;
    unsigned int rect_array_ = 0U;
    unsigned int rect_buffer_ = 0U;
};

}  // namespace vne::xwin::examples
