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
 * 15_gl_resize_canvas - The window changes its width every frame while the cube renders.
 *
 * Like webgpu-samples/resizeCanvas: the width runs from 10 pixels to the start width and back every
 * 3 seconds, easing at both ends. The renderer takes the new framebuffer size each frame; the white
 * frame stays on the window edge if it keeps up. The [perf] line counts the size changes.
 *
 * Controls: Space - pause or resume the animation, ESC - quit.
 */

#include "common/example_base.h"
#include "common/gl/cube_view.h"

#include "vertexnova/xwin/window_manager.h"

#include <vertexnova/events/events.h>
#include <vertexnova/logging/logging.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {

constexpr float kCycleSeconds = 3.0F;
constexpr std::uint32_t kMinWidth = 10U;
constexpr float kSpinRadiansPerSecond = 0.6F;

/** 0 at both ends of the cycle, 1 halfway, easing in and out like CSS `ease`. */
float widthFraction(float seconds) {
    const float t = std::fmod(seconds, kCycleSeconds) / kCycleSeconds;
    const float u = t < 0.5F ? 2.0F * t : 2.0F * (1.0F - t);
    return u * u * (3.0F - 2.0F * u);
}

}  // namespace

class GlResizeCanvasExample final : public vne::xwin::examples::ExampleBase {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        vne::xwin::examples::ExampleConfig config;
        config.title = "15 GL Resize Canvas";
        config.width = 960U;
        config.height = 600U;
        config.cap_frame_rate = false;  // vsync sets the pace
        config.owns_rendering = true;
        return config;
    }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& mgr) override {
        if (!mgr.getCapabilities().resize) {
            VNE_LOG_WARN << "This window system does not let a program resize its window.";
            return false;
        }
        view_ = vne::xwin::examples::CubeView::create(mgr.getPrimaryWindow());
        if (!view_) {
            return false;
        }
        // In a browser a lone window starts as wide as the page, so the animation spans all of it.
        full_size_ = window.getSize();
        VNE_LOG_INFO << "Width runs from " << kMinWidth << " to " << full_size_.width << " every " << kCycleSeconds
                     << " s.  Space=pause  ESC=quit";
        return true;
    }

    bool onFrame(float dt) override {
        const auto& window = view_->window();
        if (is_animating_) {
            seconds_ += dt;
            const auto width = static_cast<std::uint32_t>(
                std::lround(static_cast<float>(kMinWidth)
                            + static_cast<float>(full_size_.width - kMinWidth) * widthFraction(seconds_)));
            if (width != requested_width_) {
                requested_width_ = width;
                window->resize(width, full_size_.height);
            }
        }
        if (window->isMinimized() || !window->isVisible()) {
            return true;
        }

        frame_.yaw += dt * kSpinRadiansPerSecond;
        frame_.border_pixels = std::max(2.0F, std::round(3.0F * window->getDpiScale()));
        stats_.add(view_->render(frame_), window->getFramebufferSize());
        return true;
    }

    void onEvent(const vne::events::Event& event) override {
        if (event.type() == vne::events::EventType::eKeyPressed
            && static_cast<const vne::events::KeyPressedEvent&>(event).keyCode() == vne::events::KeyCode::eSpace) {
            is_animating_ = !is_animating_;
            VNE_LOG_INFO << "-> animation " << (is_animating_ ? "on" : "paused");
        }
    }

    void onShutdown() override { view_.reset(); }

   private:
    std::unique_ptr<vne::xwin::examples::CubeView> view_;
    vne::xwin::examples::CubeFrame frame_;
    vne::xwin::examples::PerfStats stats_;
    vne::xwin::WindowSize full_size_;
    std::uint32_t requested_width_ = 0U;
    float seconds_ = 0.0F;
    bool is_animating_ = true;
};

std::unique_ptr<vne::xwin::examples::ExampleBase> createExample() {
    return std::make_unique<GlResizeCanvasExample>();
}
