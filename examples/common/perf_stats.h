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

#include "common/example_log.h"

#include "vertexnova/xwin/xwin_types.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace vne::xwin::examples {

/** @brief Where the time of one rendered frame went, in milliseconds. */
struct FrameTiming {
    float draw_ms{0.0F};  ///< Issuing the draw calls
    float swap_ms{0.0F};  ///< Presenting; includes the wait for vsync
};

/**
 * @brief Collects frame times and logs a "[perf]" line once a second.
 *
 * @warning Not thread-safe. Use it from the thread that renders.
 */
class PerfStats {
   public:
    /**
     * @brief Adds one rendered frame.
     * @param timing How long drawing and presenting took.
     * @param framebuffer The size the frame was drawn at; changes are counted.
     */
    void add(const FrameTiming& timing, WindowSize framebuffer) {
        const Clock::time_point now = Clock::now();
        if (!has_started_) {
            has_started_ = true;
            last_frame_ = now;
            report_start_ = now;
            size_ = framebuffer;
            return;
        }
        worst_ms_ = std::max(worst_ms_, Milliseconds(now - last_frame_).count());
        last_frame_ = now;
        draw_ms_ += timing.draw_ms;
        swap_ms_ += timing.swap_ms;
        ++frames_;
        if (framebuffer != size_) {
            size_ = framebuffer;
            ++size_changes_;
        }

        if (now - report_start_ < kReportInterval) {
            return;
        }
        const float seconds = std::chrono::duration<float>(now - report_start_).count();
        const auto frames = static_cast<float>(frames_);
        frame_ms_ = seconds * 1000.0F / frames;
        std::array<char, kLineCapacity> line{};
        std::snprintf(line.data(),
                      line.size(),
                      "%.1f fps | frame %.2f ms, worst %.2f | draw %.2f, swap %.2f | %ux%u, %u size changes",
                      static_cast<double>(frames / seconds),
                      static_cast<double>(frame_ms_),
                      static_cast<double>(worst_ms_),
                      static_cast<double>(draw_ms_ / frames),
                      static_cast<double>(swap_ms_ / frames),
                      size_.width,
                      size_.height,
                      size_changes_);
        VNE_LOG_INFO << "[perf] " << line.data();

        report_start_ = now;
        frames_ = 0U;
        size_changes_ = 0U;
        worst_ms_ = 0.0F;
        draw_ms_ = 0.0F;
        swap_ms_ = 0.0F;
    }

    /** @return The average frame time of the last full second; 0 before that. */
    [[nodiscard]] float frameMs() const noexcept { return frame_ms_; }

   private:
    using Clock = std::chrono::steady_clock;
    using Milliseconds = std::chrono::duration<float, std::milli>;

    static constexpr std::chrono::seconds kReportInterval{1};
    static constexpr std::size_t kLineCapacity = 192U;

    Clock::time_point report_start_{};
    Clock::time_point last_frame_{};
    WindowSize size_{};
    std::uint32_t frames_{0U};
    std::uint32_t size_changes_{0U};
    float worst_ms_{0.0F};
    float draw_ms_{0.0F};
    float swap_ms_{0.0F};
    float frame_ms_{0.0F};
    bool has_started_{false};
};

}  // namespace vne::xwin::examples
