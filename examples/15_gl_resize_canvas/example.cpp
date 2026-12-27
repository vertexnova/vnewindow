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
 * @file example.cpp
 *
 * 15_gl_resize_canvas - The window changes its width every frame while the cube renders.
 *
 * Like webgpu-samples/resizeCanvas: the width runs from 10 pixels to the start width and back every
 * 3 seconds, easing at both ends. The renderer takes the new framebuffer size each frame; the white
 * frame stays on the window edge if it keeps up. The [perf] line counts the size changes.
 *
 * Controls: Space - pause or resume the animation, ESC - quit.
 */

#include "common/example.h"
#include "common/example_log.h"
#include "common/gl/cube_animation.h"
#include "common/gl/cube_view.h"
#include "common/perf_stats.h"

#include "vertexnova/events/events.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_manager.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <thread>

namespace {

namespace events = vne::events;
namespace examples = vne::xwin::examples;

constexpr float kCycleSeconds{3.0F};
constexpr std::uint32_t kMinWidth{10U};

/** 0 at both ends of the cycle, 1 halfway, easing in and out like CSS `ease`. */
[[nodiscard]] float widthFraction(float seconds) {
    const float cycle_position = std::fmod(seconds, kCycleSeconds) / kCycleSeconds;
    const float ramp = cycle_position < 0.5F ? 2.0F * cycle_position : 2.0F * (1.0F - cycle_position);
    return ramp * ramp * (3.0F - 2.0F * ramp);  // smoothstep
}

class GlResizeCanvasExample final : public examples::IExample {
   public:
    examples::ExampleConfig configure() override {
        return {.title = "15 GL Resize Canvas",
                .width = 960U,
                .height = 600U,
                .should_cap_frame_rate = false,  // vsync sets the pace
                .has_own_renderer = true};
    }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& manager) override {
        if (!manager.getCapabilities().resize) {
            VNE_LOG_WARN << "This window system does not let a program resize its window.";
            return false;
        }
        view_ = examples::CubeView::create(manager.getPrimaryWindow());
        if (!view_) {
            return false;
        }
        // In a browser a lone window starts as wide as the page, so the animation spans all of it.
        full_size_ = window.getSize();
        VNE_LOG_INFO << "Width runs from " << kMinWidth << " to " << full_size_.width << " every " << kCycleSeconds
                     << " s.  Space=pause  ESC=quit";
        return true;
    }

    bool onFrame(float dt_seconds) override {
        const auto& window = view_->window();
        if (is_animating_) {
            seconds_ += dt_seconds;
            // A window that starts narrower than kMinWidth animates from its own width.
            const std::uint32_t min_width = std::min(kMinWidth, full_size_.width);
            const auto width = static_cast<std::uint32_t>(
                std::lround(static_cast<float>(min_width)
                            + static_cast<float>(full_size_.width - min_width) * widthFraction(seconds_)));
            if (width != requested_width_) {
                requested_width_ = width;
                window->resize(width, full_size_.height);
            }
        }
        if (window->isMinimized() || !window->isVisible()) {
            std::this_thread::sleep_for(examples::kIdlePause);
            return true;
        }
        frame_.yaw += dt_seconds * examples::kSpinRadiansPerSecond;
        frame_.border_pixels = examples::borderPixelsFor(window->getDpiScale());
        stats_.add(view_->render(frame_), window->getFramebufferSize());
        return true;
    }

    void onEvent(const events::Event& event) override {
        if (event.type() == events::EventType::eKeyPressed
            && static_cast<const events::KeyPressedEvent&>(event).keyCode() == events::KeyCode::eSpace) {
            is_animating_ = !is_animating_;
            VNE_LOG_INFO << "-> animation " << (is_animating_ ? "on" : "paused");
        }
    }

    void onShutdown() override { view_.reset(); }

   private:
    std::unique_ptr<examples::CubeView> view_;
    examples::CubeFrame frame_;
    examples::PerfStats stats_;
    vne::xwin::WindowSize full_size_{};
    std::uint32_t requested_width_{0U};
    float seconds_{0.0F};
    bool is_animating_{true};
};

}  // namespace

std::unique_ptr<examples::IExample> createExample() {
    return std::make_unique<GlResizeCanvasExample>();
}
