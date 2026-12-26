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
 * @file logo.h
 *
 * The VertexNova medallion of icons/vertexnova_logo_medallion_with_text.svg, without the lettering,
 * drawn at any size. The shapes and colors are those of the SVG; change both together.
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace vne::xwin::examples {

namespace logo_detail {

struct Color {
    float r, g, b;
};

inline Color mix(Color from, Color to, float t) {
    t = std::clamp(t, 0.0F, 1.0F);
    return {from.r + (to.r - from.r) * t, from.g + (to.g - from.g) * t, from.b + (to.b - from.b) * t};
}

/** An SVG linearGradient from (0,0) to (1,1) of the box (left, top, width, height). */
inline Color diagonal(Color from, Color to, float x, float y, float left, float top, float width, float height) {
    return mix(from, to, ((x - left) / width + (y - top) / height) / 2.0F);
}

/** Color of the point (x, y) of the medallion, centered at (60, 60) as in the SVG. False outside. */
inline bool sample(float x, float y, Color& color) {
    const float dx = x - 60.0F;
    const float dy = y - 60.0F;
    const float radius = std::hypot(dx, dy);
    if (radius > 50.0F) {
        return false;
    }
    if (radius > 44.0F) {
        color = diagonal({253, 186, 116}, {249, 115, 22}, x, y, 10.0F, 10.0F, 100.0F, 100.0F);
        return true;
    }

    // Radial field: center (50%, 40%) and radius 70% of the inner circle's box.
    const float field = std::hypot(x - 60.0F, y - (16.0F + 0.4F * 88.0F)) / (0.7F * 88.0F);
    color = field < 0.6F ? mix({229, 231, 235}, {156, 163, 175}, field / 0.6F)
                         : mix({156, 163, 175}, {55, 65, 81}, (field - 0.6F) / 0.4F);

    // The diamond, then the three colored quarters on it.
    if (std::abs(dx) / 30.0F + std::abs(dy) / 32.0F > 1.0F) {
        return true;
    }
    color = mix(color, {11, 18, 32}, 0.75F);
    if (dx >= 0.0F && dy < 0.0F) {
        color = mix(color, diagonal({96, 165, 250}, {29, 78, 216}, x, y, 60.0F, 28.0F, 30.0F, 32.0F), 0.95F);
    } else if (dx < 0.0F && dy < 0.0F) {
        color = mix(color, diagonal({207, 250, 224}, {52, 211, 153}, x, y, 30.0F, 28.0F, 30.0F, 32.0F), 0.95F);
    } else if (dx >= 0.0F) {
        color = mix(color, diagonal({248, 113, 113}, {185, 28, 28}, x, y, 60.0F, 60.0F, 30.0F, 32.0F), 0.95F);
    }
    return true;
}

}  // namespace logo_detail

/** @return side x side RGBA8 pixels, top row first, transparent around the medallion. */
inline std::vector<uint8_t> makeLogo(uint32_t side) {
    constexpr int kSamples = 4;  // per pixel and direction, to smooth the edges
    std::vector<uint8_t> pixels(static_cast<std::size_t>(side) * side * 4U, 0);
    const float scale = 100.0F / static_cast<float>(side);
    for (uint32_t row = 0; row < side; ++row) {
        for (uint32_t column = 0; column < side; ++column) {
            logo_detail::Color sum{0.0F, 0.0F, 0.0F};
            int hits = 0;
            for (int i = 0; i < kSamples * kSamples; ++i) {
                const float sx = (static_cast<float>(i % kSamples) + 0.5F) / kSamples;
                const float sy = (static_cast<float>(i / kSamples) + 0.5F) / kSamples;
                logo_detail::Color color{};
                if (logo_detail::sample(10.0F + (static_cast<float>(column) + sx) * scale,
                                        10.0F + (static_cast<float>(row) + sy) * scale,
                                        color)) {
                    sum = {sum.r + color.r, sum.g + color.g, sum.b + color.b};
                    ++hits;
                }
            }
            if (hits == 0) {
                continue;
            }
            const std::size_t at = (static_cast<std::size_t>(row) * side + column) * 4U;
            const auto count = static_cast<float>(hits);
            pixels[at] = static_cast<uint8_t>(std::lround(sum.r / count));
            pixels[at + 1U] = static_cast<uint8_t>(std::lround(sum.g / count));
            pixels[at + 2U] = static_cast<uint8_t>(std::lround(sum.b / count));
            pixels[at + 3U] = static_cast<uint8_t>(hits * 255 / (kSamples * kSamples));
        }
    }
    return pixels;
}

}  // namespace vne::xwin::examples
