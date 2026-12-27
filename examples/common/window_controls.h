#pragma once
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
 * @file window_controls.h
 *
 * Keys that drive every window-state setter, shared by 03_window_state and 10_gl_cube. Each key
 * issues one Window call and says so when the backend cannot carry it out.
 */

#include "vertexnova/events/event.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_capabilities.h"

#include <cstdint>
#include <string_view>

namespace vne::xwin::examples {

/**
 * @brief Maps keys pressed in one window to that window's setters.
 *
 * @warning Not thread-safe. Use it on the main thread, which owns the window.
 */
class WindowControls {
   public:
    /**
     * @brief Starts handling keys of @p window.
     * @param window Must stay alive until detach().
     * @param capabilities What the backend supports; unsupported commands are still issued and logged as such.
     */
    void attach(Window& window, const WindowCapabilities& capabilities);

    /** @brief Stops handling keys. Call it before the window is destroyed. */
    void detach() noexcept { window_ = nullptr; }

    /** @brief Runs the command of a key pressed in the attached window. */
    void onEvent(const vne::events::Event& event);

    /** @brief Shows a hidden window again once its time is up. Call it once per frame. */
    void update(float dt_seconds);

    /** @brief Logs mode, size, position, DPI scale and flags of the attached window. */
    void logState(std::string_view when) const;

    /** @brief Logs the key bindings. */
    static void logHelp();

   private:
    void cycleCursor();
    void toggleLimits();
    void nudge(int dx, int dy);
    void resizeBy(int delta);

    Window* window_{nullptr};
    WindowCapabilities capabilities_{};
    float hidden_seconds_{0.0F};
    std::uint32_t title_count_{0U};
    bool has_limits_{false};
};

}  // namespace vne::xwin::examples
