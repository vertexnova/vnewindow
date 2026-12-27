#pragma once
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

/**
 * @file example_runner.h
 *
 * Drives one IExample on any platform. The platform entry points (desktop main(), the UIKit scene
 * delegate, the Emscripten main loop) call these methods and need no knowledge of the backend.
 */

#include "common/example.h"
#include "common/logging_guard.h"
#include "common/clear_pass.h"

#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_manager.h"

#include <chrono>
#include <memory>

namespace vne::xwin::examples {

/**
 * @brief Opens the main window, pumps events and calls the example once per frame.
 *
 * @warning Not thread-safe. Create, use and destroy it on the main thread.
 */
class ExampleRunner {
   public:
    /** @param example The example to run; must not be null. */
    explicit ExampleRunner(std::unique_ptr<IExample> example);
    ~ExampleRunner();

    ExampleRunner(const ExampleRunner&) = delete;
    ExampleRunner& operator=(const ExampleRunner&) = delete;
    ExampleRunner(ExampleRunner&&) = delete;
    ExampleRunner& operator=(ExampleRunner&&) = delete;

    /**
     * @brief Sets host data for WindowDescriptor::platform_data, such as the UIWindowScene* on iOS
     *        and visionOS. Call it before initialize().
     */
    void setPlatformData(void* data) noexcept { platform_data_ = data; }

    /**
     * @brief Opens the main window, registers the event listener and calls IExample::onInit().
     * @return False with the reason logged; the runner is shut down by then.
     */
    [[nodiscard]] bool initialize();

    /**
     * @brief Runs one frame: pumps the events, then calls IExample::onFrame().
     * @return False once the main window closes, ESC is pressed, onFrame() returns false, or the
     *         null backend has run its one smoke cycle.
     */
    [[nodiscard]] bool tick();

    /**
     * @brief Calls IExample::onPause(). Call it when the application stops being active, before
     *        the frames stop, as the UIKit scene delegate does.
     */
    void pause();

    /** @brief Calls IExample::onResume(). Call it when the application is active again. */
    void resume();

    /**
     * @brief Calls IExample::onShutdown() while the windows still exist, then closes them.
     *        Later calls do nothing.
     */
    void shutdown();

    /**
     * @brief The desktop loop: calls tick() until it returns false, then shutdown().
     * @return 0 after a clean exit, 1 when initialize() has not succeeded.
     */
    [[nodiscard]] int run();

    /** @return The main window, or nullptr before initialize() and after shutdown(). */
    [[nodiscard]] Window* window() const noexcept { return window_.get(); }

   private:
    using Clock = std::chrono::steady_clock;

    class RunnerListener;

    void requestClose() noexcept;

    LoggingGuard logging_guard_;  ///< First member, so logging outlives the example and its windows
    std::unique_ptr<IExample> example_;
    std::shared_ptr<WindowManager> manager_;
    std::shared_ptr<Window> window_;
    std::unique_ptr<ClearPass> clear_pass_;  ///< Fills the main window when the example draws nothing
    std::shared_ptr<RunnerListener> listener_;
    Clock::time_point last_time_{};
    void* platform_data_{nullptr};
    bool is_initialized_{false};
    bool is_running_{false};
    bool is_example_started_{false};
    bool is_paused_{false};
    bool should_cap_frame_rate_{true};
};

}  // namespace vne::xwin::examples
