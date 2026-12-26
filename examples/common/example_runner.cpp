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

#include "vertexnova/common/macros.h"
#include "vertexnova/events/events.h"
#include "vertexnova/xwin/window_descriptor.h"
#include "vertexnova/xwin/window_factory.h"
#include "vertexnova/xwin/xwin_types.h"

#include "vertexnova/logging/logging.h"

#include <algorithm>
#include <array>
#include <thread>

namespace vne::xwin::examples {

namespace {

constexpr std::chrono::milliseconds kFrameInterval{16};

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
    vne::events::EventType::eMouseButtonDoubleClicked,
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

// ---------------------------------------------------------------------------
// Inner event listener
// ---------------------------------------------------------------------------

class ExampleRunner::RunnerListener : public vne::events::EventListener {
   public:
    explicit RunnerListener(ExampleRunner* runner)
        : runner_(runner) {}

    void onEvent(const vne::events::Event& event) override {
        if (!runner_) {
            return;
        }
        if (event.type() == vne::events::EventType::eWindowClose) {
            // Only exit when the runner's primary window closes; child windows may close independently.
            if (runner_->window_ && event.windowId() == runner_->window_->getId()) {
                runner_->onCloseRequest();
            }
        }
        if (event.type() == vne::events::EventType::eKeyPressed) {
            const auto* ke = dynamic_cast<const vne::events::KeyPressedEvent*>(&event);
            if (ke && ke->keyCode() == vne::events::KeyCode::eEscape) {
                VNE_LOG_INFO << "[ExampleRunner] ESC pressed - closing.";
                runner_->onCloseRequest();
            }
        }
        if (runner_->example_) {
            runner_->example_->onEvent(event);
        }
    }

   private:
    ExampleRunner* runner_ = nullptr;
};

// ---------------------------------------------------------------------------
// ExampleRunner
// ---------------------------------------------------------------------------

ExampleRunner::ExampleRunner(std::unique_ptr<ExampleBase> example)
    : example_(std::move(example)) {
    VNE_ASSERT_MSG(example_ != nullptr, "ExampleRunner requires a non-null ExampleBase");
}

ExampleRunner::~ExampleRunner() {
    shutdown();
}

bool ExampleRunner::initialize() {
    if (is_initialized_) {
        return true;
    }

    if (!example_) {
        VNE_LOG_ERROR << "[ExampleRunner] initialize() failed: example is null.";
        return false;
    }

    const ExampleConfig cfg = example_->configure();
    should_cap_frame_rate_ = cfg.cap_frame_rate;

    WindowDescriptor desc(cfg.title, cfg.width, cfg.height);
    desc.enable_events = cfg.enable_events;
    desc.enable_input = cfg.enable_input;
    desc.transparent = cfg.transparent;
    desc.platform_data = platform_data_;

    // The default window system of this platform; the manager comes back ready to use.
    manager_ = WindowFactory::createWindowManager();
    if (!manager_) {
        VNE_LOG_ERROR << "[ExampleRunner] createWindowManager failed: " << WindowFactory::getLastError();
        return false;
    }

    window_ = manager_->openWindow(desc);
    if (!window_) {
        VNE_LOG_ERROR << "[ExampleRunner] openWindow failed: " << WindowFactory::getLastError();
        manager_.reset();
        return false;
    }

    // Register close + escape listeners and forward all structured events.
    listener_ = std::make_shared<RunnerListener>(this);
    auto& ev = vne::events::EventManager::instance();
    for (const auto t : kForwardedEventTypes) {
        ev.registerListener(t, listener_);
    }

    is_initialized_ = true;
    is_running_ = true;
    last_time_ = Clock::now();

    // Null backend: run one clean smoke cycle then stop. There is no window to draw into, so the
    // example itself is not started.
    if (window_->getWindowAPI() == WindowAPI::eNullWindow) {
        VNE_LOG_INFO << "[ExampleRunner] Null backend - smoke cycle, then exit.";
        is_running_ = false;
        return true;
    }

    if (!cfg.owns_rendering) {
        painter_ = std::make_unique<WindowPainter>(window_);
    }

    is_example_started_ = true;
    if (!example_->onInit(*window_, *manager_)) {
        VNE_LOG_ERROR << "[ExampleRunner] the example failed to start.";
        shutdown();
        return false;
    }
    return true;
}

bool ExampleRunner::tick() {
    if (!is_initialized_ || !is_running_) {
        return false;
    }

    // OS events -> vne::events queue -> listeners
    manager_->processEvents();
    vne::events::EventManager::instance().processEvents();

    if (!is_running_ || !window_->isOpen()) {
        vne::events::Input::nextFrame();
        return false;
    }

    // Compute delta time in seconds
    const Clock::time_point now = Clock::now();
    float dt = std::chrono::duration<float>(now - last_time_).count();
    last_time_ = now;

    // Clamp to avoid spiral-of-death on hitches (e.g. breakpoint, resume)
    dt = std::min(dt, 0.25f);

    const bool keep_running = example_->onFrame(dt);
    if (painter_) {
        painter_->paint();
    }
    vne::events::Input::nextFrame();
    if (!keep_running) {
        onCloseRequest();
        return false;
    }

    return true;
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
        auto& ev = vne::events::EventManager::instance();
        for (const auto t : kForwardedEventTypes) {
            ev.unregisterListener(t, listener_.get());
        }
        listener_.reset();
    }

    painter_.reset();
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

void ExampleRunner::onCloseRequest() {
    // Windows are destroyed by shutdown(), after the example has released what draws into them.
    is_running_ = false;
}

}  // namespace vne::xwin::examples
