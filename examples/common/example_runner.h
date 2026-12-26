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
 * Platform-agnostic runtime that drives an ExampleBase lifecycle.
 * Platform entry points (desktop main.cpp, iOS AppDelegate) call these
 * methods - they never need to know which backend is active.
 */

#include "common/example_base.h"
#include "common/logging_guard.h"
#include "common/window_painter.h"

#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_manager.h"

#include <chrono>
#include <memory>

namespace vne::xwin::examples {

class ExampleRunner {
   public:
    explicit ExampleRunner(std::unique_ptr<ExampleBase> example);
    ~ExampleRunner();

    ExampleRunner(const ExampleRunner&) = delete;
    ExampleRunner& operator=(const ExampleRunner&) = delete;
    ExampleRunner(ExampleRunner&&) = delete;
    ExampleRunner& operator=(ExampleRunner&&) = delete;

    /**
     * Create window manager, open window, register listeners, call onInit().
     * Returns false on failure.
     */
    [[nodiscard]] bool initialize();

    /** Optional host-native data forwarded into WindowDescriptor::platform_data (e.g. UIWindowScene*). */
    void setPlatformData(void* data) noexcept { platform_data_ = data; }

    /**
     * Execute one frame: processEvents -> onFrame(dt) -> return running state.
     * Returns false when the runner should stop (window closed / ESC / onFrame
     * returned false / null-backend smoke cycle finished).
     */
    [[nodiscard]] bool tick();

    /**
     * Call onShutdown() while the windows still exist, then shut down the manager.
     * Safe to call multiple times.
     */
    void shutdown();

    /**
     * Desktop convenience: blocks, calling tick() until done, then shutdown().
     * Returns 0 on clean exit, 1 on init failure.
     */
    [[nodiscard]] int run();

    // Accessors for platform entry points (e.g. iOS AppDelegate)
    [[nodiscard]] Window* window() const noexcept { return window_.get(); }
    [[nodiscard]] WindowManager* windowManager() const noexcept { return manager_.get(); }

   private:
    using Clock = std::chrono::steady_clock;

    void onCloseRequest();

    std::unique_ptr<ExampleBase> example_;
    LoggingGuard logging_guard_;

    std::shared_ptr<WindowManager> manager_;
    std::shared_ptr<Window> window_;
    std::unique_ptr<WindowPainter> painter_;  ///< For examples that do not draw

    // Event listener (inner class defined in .cpp)
    class RunnerListener;
    std::shared_ptr<RunnerListener> listener_;

    bool is_initialized_ = false;
    bool is_running_ = false;
    bool is_example_started_ = false;
    bool should_cap_frame_rate_ = true;
    Clock::time_point last_time_;
    void* platform_data_ = nullptr;
};

}  // namespace vne::xwin::examples
