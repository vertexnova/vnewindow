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
 * In a browser the render thread is a Web Worker. The page canvas is handed to it as an
 * OffscreenCanvas when it starts, and it draws one frame per browser callback: a worker shows
 * its canvas only when it returns to the browser. Threads need a cross-origin isolated page, as
 * scripts/build_wasm.sh --serve provides.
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
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

#if defined(__EMSCRIPTEN__)
#include "vertexnova/xwin/wasm_canvas_transfer.h"

#include <emscripten/emscripten.h>
#include <emscripten/threading.h>
#include <pthread.h>
#endif

namespace {

using Clock = std::chrono::steady_clock;

constexpr float kSpinRadiansPerSecond = 0.6F;
constexpr float kDragRadiansPerUnit = 0.01F;
constexpr std::chrono::milliseconds kSlowFrame{200};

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

/** What only the render thread touches. */
struct RenderState {
    std::unique_ptr<vne::xwin::examples::CubeView> view;
    vne::xwin::examples::PerfStats stats;
    Clock::time_point last = Clock::now();
    float spin = 0.0F;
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
        return startRendering();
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
    bool startRendering() {
#if defined(__EMSCRIPTEN__)
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        // From here on only the worker may draw into the canvas or size it.
        emscripten_pthread_attr_settransferredcanvases(&attr, window_->getNativeHandle().canvas_id);
        vne::xwin::markCanvasControlTransferred();
        is_rendering_ = pthread_create(&render_thread_, &attr, &GlRenderThreadExample::renderThreadMain, this) == 0;
        pthread_attr_destroy(&attr);
        if (!is_rendering_) {
            VNE_LOG_ERROR << "No render thread: the page must be cross-origin isolated, as "
                             "scripts/build_wasm.sh --serve serves it.";
        }
        return is_rendering_;
#else
        render_thread_ = std::thread([this] { renderLoop(); });
        return true;
#endif
    }

    void stopRendering() {
        should_quit_ = true;
#if defined(__EMSCRIPTEN__)
        if (is_rendering_) {
            is_rendering_ = false;
            pthread_join(render_thread_, nullptr);
        }
#else
        if (render_thread_.joinable()) {
            render_thread_.join();
        }
#endif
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

    /** Creates the GL context on the calling thread. @return False with the reason logged. */
    bool beginRendering() {
        render_state_ = std::make_unique<RenderState>();
        render_state_->view = vne::xwin::examples::CubeView::create(window_);
        if (!render_state_->view) {
            render_state_.reset();
            has_failed_ = true;
            return false;
        }
        return true;
    }

#if defined(__EMSCRIPTEN__)
    static void* renderThreadMain(void* user_data) {
        auto* self = static_cast<GlRenderThreadExample*>(user_data);
        if (self->beginRendering()) {
            // The registered loop keeps the worker alive after this function returns.
            emscripten_set_main_loop_arg(&GlRenderThreadExample::renderCallback, self, 0, false);
        }
        return nullptr;
    }

    static void renderCallback(void* user_data) {
        auto* self = static_cast<GlRenderThreadExample*>(user_data);
        if (self->should_quit_) {
            self->render_state_.reset();  // the context goes with the thread that made it
            emscripten_cancel_main_loop();
            pthread_exit(nullptr);
        }
        self->renderFrame();
    }
#else
    void renderLoop() {
        constexpr std::chrono::milliseconds kHiddenPause{16};
        if (!beginRendering()) {
            return;
        }
        while (!should_quit_) {
            if (!renderFrame()) {
                std::this_thread::sleep_for(kHiddenPause);  // a swap may not wait here
            }
        }
        render_state_.reset();
    }
#endif

    /** @return False when the window is not shown and nothing was drawn. */
    bool renderFrame() {
        RenderState& state = *render_state_;
        const Scene scene = copyScene();
        const Clock::time_point now = Clock::now();
        const float seconds = std::chrono::duration<float>(now - state.last).count();
        state.last = now;
        if (!scene.is_shown) {
            return false;
        }
        if (scene.is_vsync_on != state.is_vsync_on) {
            state.is_vsync_on = scene.is_vsync_on;
            state.view->setVSync(state.is_vsync_on);
        }
        if (!scene.is_dragging) {
            state.spin += seconds * kSpinRadiansPerSecond;
        }

        vne::xwin::examples::CubeFrame frame;
        frame.yaw = state.spin + scene.yaw;
        frame.pitch = scene.pitch;
        frame.border_pixels = std::max(2.0F, std::round(3.0F * window_->getDpiScale()));
        if (scene.pointer) {
            frame.marker = vne::xwin::examples::toFramebuffer(*window_, scene.pointer->x, scene.pointer->y);
        }
        if (scene.is_slow) {
            std::this_thread::sleep_for(kSlowFrame);
        }
        state.stats.add(state.view->render(frame), window_->getFramebufferSize());
        return true;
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
    std::unique_ptr<RenderState> render_state_;  ///< Only the render thread touches it
#if defined(__EMSCRIPTEN__)
    pthread_t render_thread_{};
    bool is_rendering_ = false;
#else
    std::thread render_thread_;
#endif

    Clock::time_point last_frame_;
    Clock::time_point report_start_;
    Clock::duration longest_gap_{};
};

std::unique_ptr<vne::xwin::examples::ExampleBase> createExample() {
    return std::make_unique<GlRenderThreadExample>();
}
