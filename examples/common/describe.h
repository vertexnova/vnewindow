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

/** @file describe.h Text forms of xwin values, shared by the examples. */

#include "vertexnova/xwin/window_capabilities.h"
#include "vertexnova/xwin/xwin_types.h"

#include <string>

namespace vne::xwin::examples {

[[nodiscard]] inline const char* describe(WindowMode mode) {
    switch (mode) {
        case WindowMode::eWindowed:
            return "windowed";
        case WindowMode::eFullscreen:
            return "fullscreen";
        case WindowMode::eBorderless:
            return "borderless";
        case WindowMode::eMaximized:
            return "maximized";
    }
    return "unknown";
}

[[nodiscard]] inline const char* describe(WindowCursor cursor) {
    switch (cursor) {
        case WindowCursor::eNormal:
            return "normal";
        case WindowCursor::eHidden:
            return "hidden";
        case WindowCursor::eDisabled:
            return "disabled";
    }
    return "unknown";
}

/** @brief The features the backend has, then the ones it lacks. */
[[nodiscard]] inline std::string describe(const WindowCapabilities& caps) {
    const struct {
        const char* name;
        bool available;
    } entries[] = {
        {"multiple_windows", caps.multiple_windows},
        {"monitors", caps.monitors},
        {"position", caps.position},
        {"resize", caps.resize},
        {"resizable", caps.resizable},
        {"decorations", caps.decorations},
        {"hide", caps.hide},
        {"minimize", caps.minimize},
        {"maximize", caps.maximize},
        {"fullscreen", caps.fullscreen},
        {"always_on_top", caps.always_on_top},
        {"transparency", caps.transparency},
        {"cursor", caps.cursor},
        {"icon", caps.icon},
        {"clipboard", caps.clipboard},
        {"text_input", caps.text_input},
    };

    std::string yes;
    std::string no;
    for (const auto& entry : entries) {
        std::string& list = entry.available ? yes : no;
        list += list.empty() ? "" : " ";
        list += entry.name;
    }
    return "yes: " + (yes.empty() ? "-" : yes) + " | no: " + (no.empty() ? "-" : no);
}

}  // namespace vne::xwin::examples
