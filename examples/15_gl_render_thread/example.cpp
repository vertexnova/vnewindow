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
 * 15_gl_render_thread - Window and events on the main thread, rendering on another one.
 *
 * The rules this shows:
 *  - Only the main thread calls xwin and handles events. It passes what the renderer needs in one
 *    small struct (Scene) under a mutex.
 *  - The render thread creates, uses and destroys the GL context. Of the window it only calls
 *    getters that are allowed there: the sizes, getDpiScale() and getNativeHandle().
 *  - The render thread is joined before the window is destroyed.
 *
 * Drag turns the cube, and the cross follows the pointer. S makes every frame take 200 ms: the cube
 * stutters, while clicks are still logged at once and the main loop's longest gap stays short.
 *
 * Controls: S - slow renderer, V - vsync, ESC - quit.
 */

#include "common/example_base.h"
#include "common/gl/cube_view.h"

#include "vertexnova/xwin/window_manager.h"

#include <vertexnova/events/events.h>
#include <vertexnova/logging/logging.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include <optional>
#include <thread>

namespace {

using Clock = std::chrono::steady_clock;

constexpr float kSpinRadiansPerSecond = 0.6F;
constexpr float kDragRadiansPerUnit = 0.01F;
constexpr std::chrono::milliseconds kSlowFrame{200};
constexpr std::chrono::milliseconds kHiddenPause{16};

/** Everything the render thread needs to know. Written by the main thread, copied once per frame. */
struct Scene {
    float yaw = 0.0F;  ///< Added to the cube's spin
    float pitch = 0.4F;
    std::optional<vne::xwin::examples::CubeFrame::Point> pointer;  ///< In window units
    bool is_dragging = false;
    bool is_shown = true;  ///< isVisible() and isMinimized() may only be asked on the main thread
    bool is_slow = false;
    bool is_vsync_on = true;
};

}  // namespace

class GlRenderThreadExample final : public vne::xwin::examples::ExampleBase {
   public:
    ~GlRenderThreadExample() override { stopRendering(); }

    vne::xwin::examples::ExampleConfig configure() override {
        vne::xwin::examples::ExampleConfig config;
        config.title = "15 GL Render Thread - S = slow renderer";
        config.width = 960U;
        config.height = 640U;
        config.owns_rendering = true;
        return config;
    }

    bool onInit(vne::xwin::Window& /*window*/, vne::xwin::WindowManager& mgr) override {
        window_ = mgr.getPrimaryWindow();
        VNE_LOG_INFO << "Controls: drag=turn  S=slow renderer  V=vsync  ESC=quit";
        last_frame_ = report_start_ = Clock::now();
        render_thread_ = std::thread([this] { renderLoop(); });
        return true;
    }

    // -- Main thread ------------------------------------------------------------------------------

    bool onFrame(float /*dt*/) override {
        reportLongestGap();
        const bool is_shown = window_->isVisible() && !window_->isMinimized();
        const std::lock_guard<std::mutex> lock(mutex_);
        scene_.is_shown = is_shown;
        return !has_failed_;
    }

    void onEvent(const vne::events::Event& event) override {
        using vne::events::EventType;
        using vne::events::KeyCode;
        const std::lock_guard<std::mutex> lock(mutex_);

        switch (event.type()) {
            case EventType::eKeyPressed: {
                const KeyCode key = static_cast<const vne::events::KeyPressedEvent&>(event).keyCode();
                if (key == KeyCode::eS) {
                    scene_.is_slow = !scene_.is_slow;
                    VNE_LOG_INFO << "[main] renderer is " << (scene_.is_slow ? "slow, 200 ms per frame" : "fast");
                } else if (key == KeyCode::eV) {
                    scene_.is_vsync_on = !scene_.is_vsync_on;
                    VNE_LOG_INFO << "[main] vsync " << (scene_.is_vsync_on ? "on" : "off");
                }
                break;
            }
            case EventType::eMouseButtonPressed:
            case EventType::eMouseButtonReleased: {
                const auto& button = static_cast<const vne::events::MouseButtonEvent&>(event);
                const bool is_pressed = event.type() == EventType::eMouseButtonPressed;
                if (button.button() == vne::events::MouseButton::eLeft) {
                    scene_.is_dragging = is_pressed;
                }
                if (is_pressed && button.hasPosition()) {
                    VNE_LOG_INFO << "[main] click at " << button.x() << ", " << button.y();
                }
                break;
            }
            case EventType::eMouseMoved: {
                const auto& moved = static_cast<const vne::events::MouseMovedEvent&>(event);
                const auto x = static_cast<float>(moved.x());
                const auto y = static_cast<float>(moved.y());
                if (scene_.is_dragging && scene_.pointer) {
                    scene_.yaw += (x - scene_.pointer->x) * kDragRadiansPerUnit;
                    scene_.pitch =
                        std::clamp(scene_.pitch + (y - scene_.pointer->y) * kDragRadiansPerUnit, -1.5F, 1.5F);
                }
                scene_.pointer = {x, y};
                break;
            }
            case EventType::eWindowResize: {
                const auto& resized = static_cast<const vne::events::WindowResizeEvent&>(event);
                VNE_LOG_INFO << "[main] resize to " << resized.width() << "x" << resized.height();
                break;
            }
            default:
                break;
        }
    }

    void onShutdown() override {
        // The runner destroys the window next, so nothing may draw into it any more.
        stopRendering();
        window_.reset();
    }

   private:
    void stopRendering() {
        should_quit_ = true;
        if (render_thread_.joinable()) {
            render_thread_.join();
        }
    }

    /** The longest time between two rounds of the event loop: how late an event may be handled. */
    void reportLongestGap() {
        const Clock::time_point now = Clock::now();
        longest_gap_ = std::max(longest_gap_, now - last_frame_);
        last_frame_ = now;
        if (now - report_start_ >= std::chrono::seconds(1)) {
            VNE_LOG_INFO << "[main] longest event loop gap "
                         << std::chrono::duration_cast<std::chrono::milliseconds>(longest_gap_).count() << " ms";
            longest_gap_ = {};
            report_start_ = now;
        }
    }

    // -- Render thread ----------------------------------------------------------------------------

    void renderLoop() {
        const auto view = vne::xwin::examples::CubeView::create(window_);
        if (!view) {
            has_failed_ = true;  // the reason is logged
            return;
        }
        vne::xwin::examples::PerfStats stats;
        Clock::time_point last = Clock::now();
        float spin = 0.0F;
        bool is_vsync_on = true;

        while (!should_quit_) {
            const Scene scene = copyScene();
            const Clock::time_point now = Clock::now();
            const float seconds = std::chrono::duration<float>(now - last).count();
            last = now;
            if (!scene.is_shown) {
                std::this_thread::sleep_for(kHiddenPause);  // a swap may not wait here
                continue;
            }
            if (scene.is_vsync_on != is_vsync_on) {
                is_vsync_on = scene.is_vsync_on;
                view->setVSync(is_vsync_on);
            }
            if (!scene.is_dragging) {
                spin += seconds * kSpinRadiansPerSecond;
            }

            vne::xwin::examples::CubeFrame frame;
            frame.yaw = spin + scene.yaw;
            frame.pitch = scene.pitch;
            frame.border_pixels = std::max(2.0F, std::round(3.0F * window_->getDpiScale()));
            if (scene.pointer) {
                frame.marker = vne::xwin::examples::toFramebuffer(*window_, scene.pointer->x, scene.pointer->y);
            }
            if (scene.is_slow) {
                std::this_thread::sleep_for(kSlowFrame);
            }
            stats.add(view->render(frame), window_->getFramebufferSize());
        }
    }

    [[nodiscard]] Scene copyScene() {
        const std::lock_guard<std::mutex> lock(mutex_);
        return scene_;
    }

    std::shared_ptr<vne::xwin::Window> window_;  ///< Not changed while the render thread runs

    std::mutex mutex_;
    Scene scene_;  ///< Guarded by mutex_
    std::atomic<bool> should_quit_{false};
    std::atomic<bool> has_failed_{false};
    std::thread render_thread_;

    Clock::time_point last_frame_;
    Clock::time_point report_start_;
    Clock::duration longest_gap_{};
};

std::unique_ptr<vne::xwin::examples::ExampleBase> createExample() {
    return std::make_unique<GlRenderThreadExample>();
}
