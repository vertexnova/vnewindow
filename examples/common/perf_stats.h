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

/** @file perf_stats.h Logs frame rate and frame times once a second. */

#include "common/logging_guard.h"

#include "vertexnova/xwin/xwin_types.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>

namespace vne::xwin::examples {

/** Where the time of one rendered frame went, in milliseconds. */
struct FrameTiming {
    float draw_ms = 0.0F;  ///< Issuing the draw calls
    float swap_ms = 0.0F;  ///< Presenting; includes the wait for vsync
};

class PerfStats {
   public:
    /** Call once per rendered frame. */
    void add(const FrameTiming& timing, vne::xwin::WindowSize framebuffer) {
        const Clock::time_point now = Clock::now();
        if (frames_ == 0U && resizes_ == 0U && size_.width == 0U) {
            last_ = start_ = now;
            size_ = framebuffer;
            return;
        }
        worst_ms_ = std::max(worst_ms_, std::chrono::duration<float, std::milli>(now - last_).count());
        last_ = now;
        draw_ms_ += timing.draw_ms;
        swap_ms_ += timing.swap_ms;
        ++frames_;
        if (framebuffer != size_) {
            size_ = framebuffer;
            ++resizes_;
        }

        const float seconds = std::chrono::duration<float>(now - start_).count();
        if (seconds < 1.0F) {
            return;
        }
        const auto frames = static_cast<float>(frames_);
        frame_ms_ = seconds * 1000.0F / frames;
        char line[192];
        std::snprintf(line,
                      sizeof(line),
                      "%.1f fps | frame %.2f ms, worst %.2f | draw %.2f, swap %.2f | %ux%u, %u size changes",
                      static_cast<double>(frames / seconds),
                      static_cast<double>(frame_ms_),
                      static_cast<double>(worst_ms_),
                      static_cast<double>(draw_ms_ / frames),
                      static_cast<double>(swap_ms_ / frames),
                      size_.width,
                      size_.height,
                      resizes_);
        VNE_LOG_INFO << "[perf] " << line;
        start_ = now;
        frames_ = 0U;
        resizes_ = 0U;
        worst_ms_ = draw_ms_ = swap_ms_ = 0.0F;
    }

    /** Average frame time of the last full second; 0 before that. */
    [[nodiscard]] float frameMs() const noexcept { return frame_ms_; }

   private:
    using Clock = std::chrono::steady_clock;

    Clock::time_point start_{};
    Clock::time_point last_{};
    vne::xwin::WindowSize size_{};
    std::uint32_t frames_ = 0U;
    std::uint32_t resizes_ = 0U;
    float worst_ms_ = 0.0F;
    float draw_ms_ = 0.0F;
    float swap_ms_ = 0.0F;
    float frame_ms_ = 0.0F;
};

}  // namespace vne::xwin::examples
