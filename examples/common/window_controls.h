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
 * Keys that drive every window-state setter, shared by 03_window_state and 08_gl_cube. Each key
 * issues one Window call and says so when the backend cannot carry it out.
 */

#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_capabilities.h"

#include <vertexnova/events/events.h>

#include <cstdint>
#include <string>

namespace vne::xwin::examples {

class WindowControls {
   public:
    /** @param window Must stay alive until detach(). */
    void attach(vne::xwin::Window& window, const vne::xwin::WindowCapabilities& capabilities);
    void detach() noexcept { window_ = nullptr; }

    /** @brief Runs the command of a key pressed in the attached window. */
    void onEvent(const vne::events::Event& event);
    /** @brief Shows a hidden window again when its time is up. */
    void update(float dt);

    void logState(const char* when) const;
    static void logHelp();

   private:
    void cycleCursor();
    void toggleLimits();
    void nudge(int dx, int dy);
    void resizeBy(int delta);

    vne::xwin::Window* window_ = nullptr;
    vne::xwin::WindowCapabilities capabilities_;
    float hidden_seconds_ = 0.0F;
    std::uint32_t title_count_ = 0U;
    bool has_limits_ = false;
};

}  // namespace vne::xwin::examples
