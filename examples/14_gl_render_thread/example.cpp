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
 * 14_gl_render_thread - Window and events on the main thread, rendering on another one.
 *
 * The rules this shows:
 *  - Only the main thread calls xwin and handles events. It passes what the renderer needs in one
 *    small struct (Scene) under a mutex.
 *  - The render thread creates, uses and destroys the GL context. Of the window it only calls
 *    getters that are allowed there: the sizes, getDpiScale() and getNativeHandle().
 *  - The main thread joins the render thread with joinRenderThread() before the window is
 *    destroyed. The render thread sets a flag after its GL teardown on every way out, and the main
 *    thread waits for it. On Apple platforms that wait keeps the main run loop turning, since the
 *    context may wait for the main thread to resize its drawable.
 *  - When an iOS or visionOS scene leaves the foreground, onPause() waits until the render thread
 *    has stopped drawing and the GPU has finished; onResume() lets it draw again.
 *
 * In a browser the render thread is a Web Worker. The page canvas is handed to it as an
 * OffscreenCanvas when it starts, and it draws one frame per browser callback: a worker shows its
 * canvas only when it returns to the browser. Threads need a cross-origin isolated page, as
 * scripts/build_wasm.sh --serve provides.
 *
 * Drag turns the cube, and the cross follows the pointer. With S every frame takes 200 ms: the
 * cube stutters, while clicks are still logged at once and the main loop's longest gap stays short.
 *
 * Controls: S - slow renderer, V - vsync, ESC - quit.
 */

#include "common/example.h"
#include "common/example_log.h"
#include "common/gl/cube_animation.h"
#include "common/gl/cube_view.h"
#include "common/gl/gl_context.h"
#include "common/perf_stats.h"

#include "vertexnova/events/events.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_manager.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

#if defined(__EMSCRIPTEN__)
#include "vertexnova/xwin/wasm_canvas_transfer.h"

#include <emscripten/emscripten.h>
#include <emscripten/threading.h>
#include <pthread.h>
#else
#include <system_error>
#endif

namespace {

namespace events = vne::events;
namespace examples = vne::xwin::examples;

using Clock = std::chrono::steady_clock;

/** How long each frame takes while the renderer is slow. */
constexpr std::chrono::milliseconds kSlowFrame{200};

/** How often the main thread logs its longest event-loop gap. */
constexpr std::chrono::seconds kGapReportInterval{1};

/** Everything the render thread needs to know. Written by the main thread, copied once per frame. */
struct Scene {
    float yaw{0.0F};  ///< Added to the cube's spin
    float pitch{0.4F};
    std::optional<examples::CubeFrame::Point> pointer;  ///< In window units
    bool is_dragging{false};
    bool is_shown{true};    ///< isVisible() and isMinimized() may only be asked on the main thread
    bool is_paused{false};           ///< The application is not active; draw nothing
    std::uint64_t pause_request{0};  ///< Which onPause() asked for this pause
    bool is_slow{false};
    bool is_vsync_on{true};
};

/** What only the render thread touches. */
struct RenderState {
    std::unique_ptr<examples::CubeView> view;
    examples::PerfStats stats;
    Clock::time_point last{Clock::now()};
    float spin{0.0F};
    bool is_vsync_on{true};
};

class GlRenderThreadExample final : public examples::IExample {
   public:
    GlRenderThreadExample() = default;
    ~GlRenderThreadExample() override { stopRendering(); }

    GlRenderThreadExample(const GlRenderThreadExample&) = delete;
    GlRenderThreadExample& operator=(const GlRenderThreadExample&) = delete;
    GlRenderThreadExample(GlRenderThreadExample&&) = delete;
    GlRenderThreadExample& operator=(GlRenderThreadExample&&) = delete;

    examples::ExampleConfig configure() override {
        return {.title = "14 GL Render Thread - S = slow renderer",
                .width = 960U,
                .height = 640U,
                .has_own_renderer = true};
    }

    bool onInit(vne::xwin::Window& /*window*/, vne::xwin::WindowManager& manager) override {
        window_ = manager.getPrimaryWindow();
        VNE_LOG_INFO << "Controls: drag=turn  S=slow renderer  V=vsync  ESC=quit";
        last_frame_ = Clock::now();
        report_start_ = last_frame_;
        return startRendering();
    }

    // -- Main thread ------------------------------------------------------------------------------

    bool onFrame(float /*dt_seconds*/) override {
        reportLongestGap();
        const bool is_shown = window_->isVisible() && !window_->isMinimized();
        const std::lock_guard<std::mutex> lock(mutex_);
        scene_.is_shown = is_shown;
        return !has_failed_;
    }

    void onEvent(const events::Event& event) override {
        using events::EventType;
        using events::KeyCode;
        const std::lock_guard<std::mutex> lock(mutex_);

        switch (event.type()) {
            case EventType::eKeyPressed: {
                const KeyCode key = static_cast<const events::KeyPressedEvent&>(event).keyCode();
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
                const auto& button = static_cast<const events::MouseButtonEvent&>(event);
                const bool is_pressed = event.type() == EventType::eMouseButtonPressed;
                if (button.button() == events::MouseButton::eLeft) {
                    scene_.is_dragging = is_pressed;
                }
                if (is_pressed && button.hasPosition()) {
                    VNE_LOG_INFO << "[main] click at " << button.x() << ", " << button.y();
                }
                break;
            }
            case EventType::eMouseMoved: {
                const auto& moved = static_cast<const events::MouseMovedEvent&>(event);
                const auto x = static_cast<float>(moved.x());
                const auto y = static_cast<float>(moved.y());
                if (scene_.is_dragging && scene_.pointer) {
                    scene_.yaw += (x - scene_.pointer->x) * examples::kDragRadiansPerUnit;
                    scene_.pitch = examples::dragPitch(scene_.pitch, y - scene_.pointer->y);
                }
                scene_.pointer = examples::CubeFrame::Point{x, y};
                break;
            }
            case EventType::eWindowResize: {
                const auto& resized = static_cast<const events::WindowResizeEvent&>(event);
                VNE_LOG_INFO << "[main] resize to " << resized.width() << "x" << resized.height();
                break;
            }
            default:
                break;
        }
    }

    void onPause() override {
#if !defined(__EMSCRIPTEN__)
        if (!render_thread_.joinable()) {
            return;
        }
        std::uint64_t request = 0;
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            scene_.is_paused = true;
            request = ++pause_request_;
            scene_.pause_request = request;
        }
        // The frame in flight completes first; then the render thread finishes the GPU work.
        // An acknowledgement counts only for the pause request that produced it.
        examples::waitForRenderThread([this, request] {
            return acknowledged_pause_.load(std::memory_order_acquire) == request
                   || has_render_finished_.load(std::memory_order_acquire);
        });
        VNE_LOG_INFO << "[main] paused; the render thread has finished its GPU work";
#endif
    }

    void onResume() override {
        const std::lock_guard<std::mutex> lock(mutex_);
        scene_.is_paused = false;
        VNE_LOG_INFO << "[main] resumed";
    }

    void onShutdown() override {
        // The runner destroys the window next, so nothing may draw into it any more.
        stopRendering();
        window_.reset();
    }

   private:
    [[nodiscard]] bool startRendering() {
#if defined(__EMSCRIPTEN__)
        pthread_attr_t attributes;
        pthread_attr_init(&attributes);
        // From here on only the worker may draw into the canvas or size it.
        emscripten_pthread_attr_settransferredcanvases(&attributes, window_->getNativeHandle().canvas_id);
        vne::xwin::markCanvasControlTransferred();
        is_rendering_ =
            pthread_create(&render_thread_, &attributes, &GlRenderThreadExample::renderThreadMain, this) == 0;
        pthread_attr_destroy(&attributes);
        if (!is_rendering_) {
            VNE_LOG_ERROR << "No render thread: the page must be cross-origin isolated, as "
                             "scripts/build_wasm.sh --serve serves it.";
        }
        return is_rendering_;
#else
        try {
            render_thread_ = std::thread([this] { renderLoop(); });
        } catch (const std::system_error& error) {
            VNE_LOG_ERROR << "No render thread: " << error.what();
            return false;
        }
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
            examples::joinRenderThread(render_thread_, has_render_finished_);
        }
#endif
    }

    /** The longest time between two rounds of the event loop: how late an event may be handled. */
    void reportLongestGap() {
        const Clock::time_point now = Clock::now();
        longest_gap_ = std::max(longest_gap_, now - last_frame_);
        last_frame_ = now;
        if (now - report_start_ >= kGapReportInterval) {
            VNE_LOG_INFO << "[main] longest event loop gap "
                         << std::chrono::duration_cast<std::chrono::milliseconds>(longest_gap_).count() << " ms";
            longest_gap_ = {};
            report_start_ = now;
        }
    }

    // -- Render thread ----------------------------------------------------------------------------

    /** Creates the GL context on the calling thread. @return False with the reason logged. */
    [[nodiscard]] bool beginRendering() {
        render_state_ = std::make_unique<RenderState>();
        render_state_->view = examples::CubeView::create(window_);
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
            constexpr int kFollowAnimationFrame = 0;
            emscripten_set_main_loop_arg(&GlRenderThreadExample::renderCallback, self, kFollowAnimationFrame, false);
        }
        return nullptr;
    }

    static void renderCallback(void* user_data) {
        auto* self = static_cast<GlRenderThreadExample*>(user_data);
        if (self->should_quit_) {
            self->render_state_.reset();  // The context goes with the thread that created it.
            emscripten_cancel_main_loop();
            pthread_exit(nullptr);
        }
        static_cast<void>(self->renderFrame());
    }
#else
    void renderLoop() {
        /** Tells the main thread the GL teardown is over, on every way out of this function. */
        class FinishedSignal {
           public:
            explicit FinishedSignal(std::atomic<bool>& has_finished) noexcept
                : has_finished_{has_finished} {}
            FinishedSignal(const FinishedSignal&) = delete;
            FinishedSignal& operator=(const FinishedSignal&) = delete;
            FinishedSignal(FinishedSignal&&) = delete;
            FinishedSignal& operator=(FinishedSignal&&) = delete;
            ~FinishedSignal() { has_finished_.store(true, std::memory_order_release); }

           private:
            std::atomic<bool>& has_finished_;
        };
        const FinishedSignal signal{has_render_finished_};
        if (!beginRendering()) {
            return;
        }
        while (!should_quit_) {
            if (!renderFrame()) {
                std::this_thread::sleep_for(examples::kIdlePause);  // A swap may block while hidden.
            }
        }
        render_state_.reset();
    }
#endif

    /** @return False when the window is not shown and nothing was drawn. */
    [[nodiscard]] bool renderFrame() {
        RenderState& state = *render_state_;
        const Scene scene = copyScene();
        const Clock::time_point now = Clock::now();
        const float seconds = std::chrono::duration<float>(now - state.last).count();
        state.last = now;
        if (scene.is_paused) {
            if (acknowledged_pause_.load(std::memory_order_acquire) != scene.pause_request
                && state.view->finish()) {
                acknowledged_pause_.store(scene.pause_request, std::memory_order_release);
            }
            return false;
        }
        if (!scene.is_shown) {
            return false;
        }
        if (scene.is_vsync_on != state.is_vsync_on) {
            state.is_vsync_on = scene.is_vsync_on;
            if (!state.view->setVSync(state.is_vsync_on)) {
                VNE_LOG_INFO << "[render] vsync cannot be changed here; the system decides it";
            }
        }
        if (!scene.is_dragging) {
            state.spin += seconds * examples::kSpinRadiansPerSecond;
        }

        examples::CubeFrame frame;
        frame.yaw = state.spin + scene.yaw;
        frame.pitch = scene.pitch;
        frame.border_pixels = examples::borderPixelsFor(window_->getDpiScale());
        if (scene.pointer) {
            frame.marker = examples::toFramebuffer(*window_, scene.pointer->x, scene.pointer->y);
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
    std::uint64_t pause_request_{0};                   ///< Incremented by onPause(); guarded by mutex_
    std::atomic<std::uint64_t> acknowledged_pause_{0};  ///< Pause request whose GPU drain has finished
    std::atomic<bool> has_render_finished_{false};      ///< The render thread has torn its GL state down
    std::unique_ptr<RenderState> render_state_;     ///< Only the render thread touches it
#if defined(__EMSCRIPTEN__)
    pthread_t render_thread_{};
    bool is_rendering_{false};
#else
    std::thread render_thread_;
#endif

    Clock::time_point last_frame_{};
    Clock::time_point report_start_{};
    Clock::duration longest_gap_{};
};

}  // namespace

std::unique_ptr<examples::IExample> createExample() {
    return std::make_unique<GlRenderThreadExample>();
}
