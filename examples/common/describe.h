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

/** @file describe.h Text forms of xwin and events values, shared by the examples' log output. */

#include "vertexnova/events/types.h"
#include "vertexnova/xwin/monitor_info.h"
#include "vertexnova/xwin/window_capabilities.h"
#include "vertexnova/xwin/xwin_types.h"

#include <array>
#include <cstdint>
#include <sstream>
#include <string>
#include <string_view>

namespace vne::xwin::examples {

[[nodiscard]] inline const char* describe(WindowMode mode) noexcept {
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

[[nodiscard]] inline const char* describe(WindowCursor cursor) noexcept {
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

/** @brief "800x600". */
[[nodiscard]] inline std::string describe(WindowSize size) {
    return std::to_string(size.width) + "x" + std::to_string(size.height);
}

/** @brief The features the backend has, then the ones it lacks. */
[[nodiscard]] inline std::string describe(const WindowCapabilities& capabilities) {
    struct Feature {
        const char* name;
        bool is_available;
    };
    const auto features = std::to_array<Feature>({
        {"multiple_windows", capabilities.multiple_windows},
        {"monitors", capabilities.monitors},
        {"position", capabilities.position},
        {"resize", capabilities.resize},
        {"resizable", capabilities.resizable},
        {"decorations", capabilities.decorations},
        {"hide", capabilities.hide},
        {"minimize", capabilities.minimize},
        {"maximize", capabilities.maximize},
        {"fullscreen", capabilities.fullscreen},
        {"always_on_top", capabilities.always_on_top},
        {"transparency", capabilities.transparency},
        {"cursor", capabilities.cursor},
        {"icon", capabilities.icon},
        {"clipboard", capabilities.clipboard},
        {"text_input", capabilities.text_input},
    });

    std::string available;
    std::string missing;
    for (const Feature& feature : features) {
        std::string& list = feature.is_available ? available : missing;
        list += list.empty() ? "" : " ";
        list += feature.name;
    }
    return "yes: " + (available.empty() ? "-" : available) + " | no: " + (missing.empty() ? "-" : missing);
}

/** @brief "1: DELL U2720Q (primary)  3840x2160 at (0, 0)  work area 3840x2135  scale 2  60 Hz", numbered from 1. */
[[nodiscard]] inline std::string describe(const MonitorInfo& monitor) {
    std::ostringstream text;
    text << monitor.index + 1U << ": " << monitor.name << (monitor.is_primary ? " (primary)" : "") << "  "
         << describe(monitor.bounds.size) << " at (" << monitor.bounds.position.x << ", " << monitor.bounds.position.y
         << ")  work area " << describe(monitor.work_area.size) << "  scale " << monitor.dpi_scale << "  "
         << monitor.refresh_rate_hz << " Hz";
    return text.str();
}

/** @brief A readable key name: "Space", "F5", "Q", or "Key(330)" for keys without one. */
[[nodiscard]] inline std::string describe(vne::events::KeyCode key) {
    using vne::events::KeyCode;
    switch (key) {
        case KeyCode::eSpace:
            return "Space";
        case KeyCode::eEnter:
            return "Enter";
        case KeyCode::eEscape:
            return "Escape";
        case KeyCode::eTab:
            return "Tab";
        case KeyCode::eBackspace:
            return "Backspace";
        case KeyCode::eLeft:
            return "Left";
        case KeyCode::eRight:
            return "Right";
        case KeyCode::eUp:
            return "Up";
        case KeyCode::eDown:
            return "Down";
        case KeyCode::eLeftShift:
        case KeyCode::eRightShift:
            return "Shift";
        case KeyCode::eLeftControl:
        case KeyCode::eRightControl:
            return "Ctrl";
        case KeyCode::eLeftAlt:
        case KeyCode::eRightAlt:
            return "Alt";
        default:
            break;
    }

    const int code = static_cast<int>(key);
    if (key >= KeyCode::eF1 && key <= KeyCode::eF12) {
        return "F" + std::to_string(code - static_cast<int>(KeyCode::eF1) + 1);
    }
    // Printable keys carry their ASCII code.
    constexpr int kFirstPrintable = 33;  // after Space, which is named above
    constexpr int kLastPrintable = 126;
    if (code >= kFirstPrintable && code <= kLastPrintable) {
        return std::string(1, static_cast<char>(code));
    }
    return "Key(" + std::to_string(code) + ")";
}

/** @brief "Left", "Right", "Middle", or "Button4" for the others. */
[[nodiscard]] inline std::string describe(vne::events::MouseButton button) {
    using vne::events::MouseButton;
    switch (button) {
        case MouseButton::eLeft:
            return "Left";
        case MouseButton::eRight:
            return "Right";
        case MouseButton::eMiddle:
            return "Middle";
        default:
            return "Button" + std::to_string(static_cast<int>(button));
    }
}

/** @brief Held modifier keys as "Ctrl+Shift", or "none". */
[[nodiscard]] inline std::string describeModifiers(std::uint8_t modifiers) {
    struct Modifier {
        std::uint8_t bit;
        std::string_view name;
    };
    constexpr std::array<Modifier, 6> kModifiers{{
        {vne::events::eModCtrl, "Ctrl"},
        {vne::events::eModShift, "Shift"},
        {vne::events::eModAlt, "Alt"},
        {vne::events::eModMeta, "Meta"},
        {vne::events::eModSuper, "Super"},
        {vne::events::eModCmd, "Cmd"},
    }};

    std::string held;
    for (const Modifier& modifier : kModifiers) {
        if ((modifiers & modifier.bit) != 0U) {
            held += held.empty() ? "" : "+";
            held += modifier.name;
        }
    }
    return held.empty() ? "none" : held;
}

}  // namespace vne::xwin::examples
