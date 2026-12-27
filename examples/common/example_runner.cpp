/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   May 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

#include "common/example_runner.h"

#include "common/example_log.h"

#include "vertexnova/common/macros.h"
#include "vertexnova/events/events.h"
#include "vertexnova/xwin/window_descriptor.h"
#include "vertexnova/xwin/window_factory.h"
#include "vertexnova/xwin/xwin_types.h"

#include <algorithm>
#include <array>
#include <thread>
#include <utility>

namespace vne::xwin::examples {

namespace {

/** Pace of the desktop loop when the example caps its frame rate: about 60 Hz. */
constexpr std::chrono::milliseconds kFrameInterval{16};

/** Longest frame time passed to onFrame(), so a breakpoint or a resume does not jump the animation. */
constexpr float kMaxFrameSeconds = 0.25F;

constexpr std::array kForwardedEventTypes = {
    vne::events::EventType::eWindowClose,
    vne::events::EventType::eWindowResize,
    vne::events::EventType::eWindowFocus,
    vne::events::EventType::eKeyPressed,
    vne::events::EventType::eKeyReleased,
    vne::events::EventType::eKeyRepeat,
    vne::events::EventType::eTextInput,
    vne::events::EventType::eMouseButtonPressed,
    vne::events::EventType::eMouseButtonReleased,
    vne::events::EventType::eMouseMoved,
    vne::events::EventType::eMouseScrolled,
    vne::events::EventType::eTouchPress,
    vne::events::EventType::eTouchRelease,
    vne::events::EventType::eTouchMove,
    vne::events::EventType::eWindowMinimize,
    vne::events::EventType::eWindowRestore,
    vne::events::EventType::eWindowMove,
    vne::events::EventType::eWindowDpiChanged,
    vne::events::EventType::eWindowSafeAreaChanged,
    vne::events::EventType::eApplicationPause,
    vne::events::EventType::eApplicationResume,
    vne::events::EventType::eApplicationLowMemory,
};

}  // namespace

// ---- Event listener ------------------------------------------------------------------------------

/** Closes the example on ESC or when the main window closes, and passes every event to it. */
class ExampleRunner::RunnerListener final : public vne::events::EventListener {
   public:
    explicit RunnerListener(ExampleRunner& runner) noexcept
        : runner_{runner} {}

    void onEvent(const vne::events::Event& event) override {
        using vne::events::EventType;
        // Child windows close on their own; only the main window ends the example.
        if (event.type() == EventType::eWindowClose && runner_.window_
            && event.windowId() == runner_.window_->getId()) {
            runner_.requestClose();
        }
        if (event.type() == EventType::eKeyPressed
            && static_cast<const vne::events::KeyPressedEvent&>(event).keyCode() == vne::events::KeyCode::eEscape) {
            VNE_LOG_INFO << "[ExampleRunner] ESC pressed, closing";
            runner_.requestClose();
        }
        runner_.example_->onEvent(event);
    }

   private:
    ExampleRunner& runner_;
};

// ---- ExampleRunner -------------------------------------------------------------------------------

ExampleRunner::ExampleRunner(std::unique_ptr<IExample> example)
    : example_{std::move(example)} {
    VNE_ASSERT_MSG(example_ != nullptr, "ExampleRunner requires an example");
}

ExampleRunner::~ExampleRunner() {
    shutdown();
}

bool ExampleRunner::initialize() {
    if (is_initialized_) {
        return true;
    }
    if (!example_) {
        VNE_LOG_ERROR << "[ExampleRunner] no example to run";
        return false;
    }

    const ExampleConfig config = example_->configure();
    should_cap_frame_rate_ = config.should_cap_frame_rate;

    WindowDescriptor descriptor(config.title, config.width, config.height);
    descriptor.enable_events = config.enable_events;
    descriptor.enable_input = config.enable_input;
    descriptor.transparent = config.transparent;
    descriptor.platform_data = platform_data_;

    // The default window system of this platform; the manager comes back ready to use.
    manager_ = WindowFactory::createWindowManager();
    if (!manager_) {
        VNE_LOG_ERROR << "[ExampleRunner] createWindowManager failed: " << WindowFactory::getLastError();
        return false;
    }

    window_ = manager_->openWindow(descriptor);
    if (!window_) {
        VNE_LOG_ERROR << "[ExampleRunner] openWindow failed: " << WindowFactory::getLastError();
        manager_->shutdown();
        manager_.reset();
        return false;
    }

    listener_ = std::make_shared<RunnerListener>(*this);
    auto& event_manager = vne::events::EventManager::instance();
    for (const auto event_type : kForwardedEventTypes) {
        event_manager.registerListener(event_type, listener_);
    }

    is_initialized_ = true;
    is_running_ = true;
    last_time_ = Clock::now();

    // The null backend has no window to draw into: run one smoke cycle without starting the example.
    if (window_->getWindowAPI() == WindowAPI::eNullWindow) {
        VNE_LOG_INFO << "[ExampleRunner] null backend: one smoke cycle, then exit";
        is_running_ = false;
        return true;
    }

    if (!config.has_own_renderer) {
        clear_pass_ = std::make_unique<ClearPass>(window_);
    }

    is_example_started_ = true;
    if (!example_->onInit(*window_, *manager_)) {
        VNE_LOG_ERROR << "[ExampleRunner] the example failed to start";
        shutdown();
        return false;
    }
    return true;
}

bool ExampleRunner::tick() {
    if (!is_initialized_ || !is_running_) {
        return false;
    }

    // OS events -> vne::events queue -> listeners.
    manager_->processEvents();
    vne::events::EventManager::instance().processEvents();

    if (!is_running_ || !window_->isOpen()) {
        vne::events::Input::nextFrame();
        return false;
    }

    const Clock::time_point now = Clock::now();
    const float dt_seconds = std::min(std::chrono::duration<float>(now - last_time_).count(), kMaxFrameSeconds);
    last_time_ = now;

    const bool should_continue = example_->onFrame(dt_seconds);
    if (clear_pass_) {
        clear_pass_->render();
    }
    vne::events::Input::nextFrame();
    if (!should_continue) {
        requestClose();
        return false;
    }
    return true;
}

void ExampleRunner::pause() {
    if (is_example_started_ && !is_paused_) {
        is_paused_ = true;
        example_->onPause();
    }
}

void ExampleRunner::resume() {
    if (is_example_started_ && is_paused_) {
        is_paused_ = false;
        last_time_ = Clock::now();  // The pause is no frame time.
        example_->onResume();
    }
}

void ExampleRunner::shutdown() {
    if (!is_initialized_) {
        return;
    }
    is_initialized_ = false;
    is_running_ = false;

    // Before the windows go away, so that renderers can release their surfaces.
    if (is_example_started_) {
        is_example_started_ = false;
        example_->onShutdown();
    }

    if (listener_) {
        auto& event_manager = vne::events::EventManager::instance();
        for (const auto event_type : kForwardedEventTypes) {
            event_manager.unregisterListener(event_type, listener_.get());
        }
        listener_.reset();
    }

    clear_pass_.reset();
    window_.reset();
    if (manager_) {
        manager_->shutdown();
        manager_.reset();
    }
}

int ExampleRunner::run() {
    if (!is_initialized_) {
        return 1;
    }

    Clock::time_point next_frame = Clock::now();
    while (tick()) {
        if (should_cap_frame_rate_) {
            next_frame = std::max(next_frame + kFrameInterval, Clock::now());
            std::this_thread::sleep_until(next_frame);
        }
    }

    shutdown();
    return 0;
}

void ExampleRunner::requestClose() noexcept {
    // shutdown() destroys the windows, after the example has released what draws into them.
    is_running_ = false;
}

}  // namespace vne::xwin::examples
