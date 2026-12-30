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
 * @file example.h
 *
 * The interface every vnexwin example implements.
 *
 * Usage:
 *   1. Implement IExample. configure() is required; onInit(), onFrame(), onEvent() and onShutdown()
 *      are optional.
 *   2. Define createExample() in the example's example.cpp.
 *   3. Add the target with vne_add_example() in its CMakeLists.txt.
 *
 * The platform entry point that vne_add_example() adds calls createExample() and drives the
 * lifecycle through ExampleRunner: a blocking loop on desktop, CADisplayLink on iOS and visionOS,
 * and the Emscripten main loop on the web.
 */

#include "vertexnova/events/event.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_manager.h"

#include <cstdint>
#include <memory>
#include <string>

namespace vne::xwin::examples {

/** @brief The main window and loop settings an example asks for before its window opens. */
struct ExampleConfig {
    std::string title{"VneCrossWindow Example"};
    std::uint32_t width{800U};
    std::uint32_t height{600U};
    bool enable_events{true};          ///< Push window events to vne::events::EventManager
    bool enable_input{true};           ///< Mirror input into vne::events::Input
    bool should_cap_frame_rate{true};  ///< Desktop loop sleeps to about 60 Hz; off when vsync paces
    bool transparent{false};           ///< Show the desktop through pixels drawn with alpha < 1
    bool has_own_renderer{false};      ///< The example draws the main window; else the runner fills it
};

/**
 * @brief The lifecycle of one example, driven by ExampleRunner.
 *
 * @warning Not thread-safe. The runner calls every method on the main thread.
 */
class IExample {
   public:
    virtual ~IExample() = default;

    IExample(const IExample&) = delete;
    IExample& operator=(const IExample&) = delete;
    IExample(IExample&&) = delete;
    IExample& operator=(IExample&&) = delete;

    /** @brief Window title, size and loop settings. Called once, before the main window opens. */
    [[nodiscard]] virtual ExampleConfig configure() = 0;

    /**
     * @brief Called once the main window is open.
     * @param window The main window. It stays valid until onShutdown() returns.
     * @param manager The manager that owns every window of the example.
     * @return False to stop the example. onShutdown() still runs.
     */
    [[nodiscard]] virtual bool onInit(Window& /*window*/, WindowManager& /*manager*/) { return true; }

    /**
     * @brief Called once per frame.
     * @param dt_seconds Time since the previous frame, at most 0.25 seconds.
     * @return False to close the example.
     */
    [[nodiscard]] virtual bool onFrame(float /*dt_seconds*/) { return true; }

    /** @brief Called for every vne::events event, from any window of the example. */
    virtual void onEvent(const vne::events::Event& /*event*/) {}

    /**
     * @brief Called when the application stops being active, as when an iOS or visionOS scene
     *        leaves the foreground. Return only once nothing draws any more and the GPU work is done.
     */
    virtual void onPause() {}

    /** @brief Called when the application is active again after onPause(). */
    virtual void onResume() {}

    /** @brief Called once before the windows are destroyed, if onInit() ran. Release graphics objects here. */
    virtual void onShutdown() {}

   protected:
    IExample() = default;
};

}  // namespace vne::xwin::examples

/** @brief Defined once per example, in its example.cpp. The platform entry point calls it. */
[[nodiscard]] std::unique_ptr<vne::xwin::examples::IExample> createExample();
