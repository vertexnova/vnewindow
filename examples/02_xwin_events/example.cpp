/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   April 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

/**
 * @file example.cpp
 *
 * 02_xwin_events - vne::xwin and vne::events together.
 *
 * Logs keyboard, mouse, touch, window-state and application-lifecycle events. There is one event
 * path: every native event arrives as a vne::events::Event carrying the id of the window that
 * produced it.
 */

#include "common/describe.h"
#include "common/example.h"
#include "common/example_log.h"

#include "vertexnova/events/events.h"
#include "vertexnova/xwin/window_factory.h"

#include <array>
#include <cstdint>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

namespace {

namespace events = vne::events;

/** Frames between two reports of the held keys. */
constexpr std::uint32_t kPollIntervalFrames{60U};

/** Keys whose held state the frame loop reports. */
constexpr std::array<std::pair<events::KeyCode, std::string_view>, 11> kWatchedKeys{{
    {events::KeyCode::eSpace, "Space"},
    {events::KeyCode::eW, "W"},
    {events::KeyCode::eA, "A"},
    {events::KeyCode::eS, "S"},
    {events::KeyCode::eD, "D"},
    {events::KeyCode::eLeft, "Left"},
    {events::KeyCode::eRight, "Right"},
    {events::KeyCode::eUp, "Up"},
    {events::KeyCode::eDown, "Down"},
    {events::KeyCode::eLeftShift, "Shift"},
    {events::KeyCode::eLeftControl, "Ctrl"},
}};

[[nodiscard]] std::string formatPoint(double x, double y) {
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(1) << x << ", " << y;
    return stream.str();
}

[[nodiscard]] const char* touchPhase(events::EventType type) noexcept {
    switch (type) {
        case events::EventType::eTouchPress:
            return "BEGIN";
        case events::EventType::eTouchRelease:
            return "END";
        default:
            return "MOVED";
    }
}

class XwinEventsExample final : public vne::xwin::examples::IExample {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        return {.title = "02 XWin Events - Comprehensive Input", .width = 1000U, .height = 700U};
    }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& manager) override {
        VNE_LOG_INFO << "02_xwin_events ready.";
        VNE_LOG_INFO << "Try keyboard, mouse, touch, resize, focus and minimize, and hold movement keys.";
        VNE_LOG_INFO << "Every line below is one vne::events event.";
        VNE_LOG_INFO << "Runner API: window=" << vne::xwin::toString(window.getWindowAPI())
                     << " platform=" << manager.getPlatformInfo();
        return true;
    }

    void onEvent(const events::Event& event) override {
        using events::EventType;
        using vne::xwin::examples::describe;
        using vne::xwin::examples::describeModifiers;

        switch (event.type()) {
            case EventType::eWindowClose:
                VNE_LOG_INFO << "[WINDOW] CLOSE";
                return;
            case EventType::eKeyPressed: {
                const auto& key = static_cast<const events::KeyPressedEvent&>(event);
                VNE_LOG_INFO << "[KEY   ] " << std::left << std::setw(8) << "DOWN"
                             << " " << std::setw(12) << describe(key.keyCode()) << " mods: " << std::setw(14)
                             << describeModifiers(key.modifiers()) << " repeat: no";
                return;
            }
            case EventType::eKeyReleased: {
                const auto& key = static_cast<const events::KeyReleasedEvent&>(event);
                VNE_LOG_INFO << "[KEY   ] " << std::left << std::setw(8) << "UP"
                             << " " << describe(key.keyCode());
                return;
            }
            case EventType::eKeyRepeat: {
                const auto& key = static_cast<const events::KeyRepeatEvent&>(event);
                VNE_LOG_INFO << "[KEY   ] " << std::left << std::setw(8) << "REPEAT"
                             << " " << std::setw(12) << describe(key.keyCode()) << " count: " << key.repeatCount();
                return;
            }
            case EventType::eTextInput: {
                const auto& text = static_cast<const events::TextInputEvent&>(event);
                VNE_LOG_INFO << "[TEXT  ] " << std::left << std::setw(8) << "INPUT"
                             << " \"" << text.text() << "\"";
                return;
            }
            case EventType::eMouseButtonPressed:
            case EventType::eMouseButtonReleased: {
                const auto& button = static_cast<const events::MouseButtonEvent&>(event);
                const char* state = event.type() == EventType::eMouseButtonPressed ? "DOWN" : "UP";
                if (button.hasPosition()) {
                    VNE_LOG_INFO << "[MOUSE ] BTN      " << std::setw(7) << describe(button.button()) << " "
                                 << std::setw(6) << state << " at (" << formatPoint(button.x(), button.y()) << ")";
                } else {
                    VNE_LOG_INFO << "[MOUSE ] BTN      " << std::setw(7) << describe(button.button()) << " " << state;
                }
                return;
            }
            case EventType::eMouseMoved: {
                // Logged only while dragging, or every motion would flood the log.
                if (!events::Input::isMouseButtonPressed(static_cast<int>(events::MouseButton::eLeft))) {
                    return;
                }
                const auto& moved = static_cast<const events::MouseMovedEvent&>(event);
                VNE_LOG_INFO << "[MOUSE ] MOVED    x=" << std::fixed << std::setprecision(1) << moved.x()
                             << "  y=" << moved.y();
                return;
            }
            case EventType::eMouseScrolled: {
                const auto& scroll = static_cast<const events::MouseScrolledEvent&>(event);
                VNE_LOG_INFO << "[MOUSE ] SCROLL   dx=" << std::fixed << std::setprecision(1) << scroll.xOffset()
                             << "  dy=" << scroll.yOffset();
                return;
            }
            case EventType::eTouchPress:
            case EventType::eTouchMove:
            case EventType::eTouchRelease: {
                const auto& touch = static_cast<const events::TouchEvent&>(event);
                VNE_LOG_INFO << "[TOUCH ] " << std::left << std::setw(8) << touchPhase(event.type())
                             << " id=" << touch.touchId() << " at (" << formatPoint(touch.x(), touch.y()) << ")";
                return;
            }
            case EventType::eWindowResize: {
                const auto& resize = static_cast<const events::WindowResizeEvent&>(event);
                VNE_LOG_INFO << "[WINDOW] RESIZE   " << resize.width() << "x" << resize.height();
                return;
            }
            case EventType::eWindowFocus: {
                const auto& focus = static_cast<const events::WindowFocusEvent&>(event);
                VNE_LOG_INFO << "[WINDOW] FOCUS    " << (focus.focused() ? "gained" : "lost");
                return;
            }
            case EventType::eWindowMinimize:
                VNE_LOG_INFO << "[WINDOW] MINIMIZE";
                return;
            case EventType::eWindowRestore:
                VNE_LOG_INFO << "[WINDOW] RESTORE";
                return;
            case EventType::eWindowMove: {
                const auto& move = static_cast<const events::WindowMoveEvent&>(event);
                VNE_LOG_INFO << "[WINDOW] MOVE     (" << move.x() << ", " << move.y() << ")";
                return;
            }
            case EventType::eWindowDpiChanged: {
                const auto& dpi = static_cast<const events::WindowDpiChangedEvent&>(event);
                VNE_LOG_INFO << "[WINDOW] DPI      scale=" << dpi.scale();
                return;
            }
            case EventType::eWindowSafeAreaChanged: {
                const auto& area = static_cast<const events::WindowSafeAreaChangedEvent&>(event);
                VNE_LOG_INFO << "[WINDOW] SAFEAREA top=" << area.top() << " left=" << area.left()
                             << " bottom=" << area.bottom() << " right=" << area.right();
                return;
            }
            case EventType::eApplicationPause:
                VNE_LOG_INFO << "[APP   ] PAUSE";
                return;
            case EventType::eApplicationResume:
                VNE_LOG_INFO << "[APP   ] RESUME";
                return;
            case EventType::eApplicationLowMemory:
                VNE_LOG_INFO << "[APP   ] LOW MEMORY";
                return;
            default:
                return;
        }
    }

    bool onFrame(float /*dt_seconds*/) override {
        ++frame_count_;
        if ((frame_count_ % kPollIntervalFrames) != 0U) {
            return true;
        }
        std::string held;
        for (const auto& [key, name] : kWatchedKeys) {
            if (events::Input::isKeyPressed(static_cast<int>(key))) {
                if (!held.empty()) {
                    held += "  ";
                }
                held += name;
            }
        }
        if (!held.empty()) {
            VNE_LOG_INFO << "[POLL  ] Held: " << held;
        }
        return true;
    }

   private:
    std::uint32_t frame_count_{0U};
};

}  // namespace

std::unique_ptr<vne::xwin::examples::IExample> createExample() {
    return std::make_unique<XwinEventsExample>();
}
