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
 * the marker show window-system mistakes: a wrong framebuffer size cuts the frame off, and a wrong
 * coordinate or DPI scale moves the marker away from the pointer.
 */

#include "vertexnova/xwin/xwin_types.h"

#include <cstdint>
#include <memory>
#include <optional>

namespace vne::xwin::examples {

/** @brief What one draw of the cube shows. */
struct CubeFrame {
    /** @brief A point in framebuffer pixels from the top-left corner. */
    struct Point {
        float x{0.0F};
        float y{0.0F};
    };

    float yaw{0.0F};       ///< Radians around the vertical axis
    float pitch{0.4F};     ///< Radians around the horizontal axis
    float distance{4.0F};  ///< Camera distance from the cube's center

    float clear_red{0.10F};
    float clear_green{0.11F};
    float clear_blue{0.13F};
    float clear_alpha{1.0F};  ///< Below 1 shows the desktop through a transparent window

    float border_pixels{0.0F};    ///< Width of the frame along the edge; 0 draws none
    std::optional<Point> marker;  ///< Where the pointer is, if anywhere
};

/** @brief A part of the framebuffer, in pixels from the top-left corner. */
struct PaneArea {
    std::uint32_t x{0U};
    std::uint32_t y{0U};
    std::uint32_t width{0U};
    std::uint32_t height{0U};
};

/**
 * @brief Draws CubeFrame values with OpenGL 3.3 core or OpenGL ES 3.0.
 *
 * @warning Not thread-safe. Create, use and destroy it with its IGlContext current.
 */
class CubeRenderer {
   public:
    /** @return nullptr with the reason logged. */
    [[nodiscard]] static std::unique_ptr<CubeRenderer> create();

    ~CubeRenderer();

    CubeRenderer(const CubeRenderer&) = delete;
    CubeRenderer& operator=(const CubeRenderer&) = delete;
    CubeRenderer(CubeRenderer&&) = delete;
    CubeRenderer& operator=(CubeRenderer&&) = delete;

    /** @brief Draws into the whole framebuffer. */
    void draw(WindowSize framebuffer, const CubeFrame& frame);

    /** @brief Draws into @p area only; the frame and the marker are relative to it. */
    void draw(WindowSize framebuffer, const PaneArea& area, const CubeFrame& frame);

    /** @brief Fills the whole framebuffer black. */
    void clear(WindowSize framebuffer);

    /** @brief Waits until the GPU has carried out every command issued so far. */
    void finish();

    /**
     * @brief Forgets the GL objects without deleting them, for when the context cannot be bound
     *        any more. Destroying the context frees them.
     */
    void abandonGlObjects() noexcept;

   private:
    CubeRenderer() = default;

    void drawRect(WindowSize framebuffer, float x, float y, float width, float height);

    // GLuint names, without the GL headers in this header.
    unsigned int program_{0U};
    int transform_location_{-1};
    unsigned int cube_array_{0U};
    unsigned int cube_buffer_{0U};
    unsigned int rect_array_{0U};
    unsigned int rect_buffer_{0U};
};

}  // namespace vne::xwin::examples
