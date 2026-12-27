/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   August 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

/**
 * @file example.cpp
 *
 * 03_window_state - Drive every window-state setter and watch what it emits.
 *
 * Each key issues one Window call; every vne::events event that results is logged with the id of
 * the window that produced it. That pairing is the point: it shows, per backend, which state
 * transitions surface as events and which are applied without one.
 *
 * Coverage differs by platform, as it should: mobile and web have no moved or maximized window.
 * WindowCapabilities says so up front, and each command is checked against it.
 */

#include "common/describe.h"
#include "common/example.h"
#include "common/example_log.h"
#include "common/window_controls.h"

#include "vertexnova/events/events.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_manager.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace {

namespace events = vne::events;

class WindowStateExample final : public vne::xwin::examples::IExample {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        return {.title = "03 Window State & Control", .width = 900U, .height = 640U};
    }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& manager) override {
        const vne::xwin::WindowCapabilities capabilities = manager.getCapabilities();
        VNE_LOG_INFO << "capabilities " << vne::xwin::examples::describe(capabilities);
        controls_.attach(window, capabilities);
        vne::xwin::examples::WindowControls::logHelp();
        VNE_LOG_INFO << "Each command logs the events it produced; silence means the backend "
                        "applied the change without surfacing one.";
        controls_.logState("startup");
        return true;
    }

    bool onFrame(float dt_seconds) override {
        controls_.update(dt_seconds);
        return true;
    }

    void onShutdown() override { controls_.detach(); }

    void onEvent(const events::Event& event) override {
        using events::EventType;

        // Commands first, so a key that changes state still logs the event it caused below.
        controls_.onEvent(event);

        switch (event.type()) {
            case EventType::eWindowResize: {
                const auto& resize = static_cast<const events::WindowResizeEvent&>(event);
                logEvent("RESIZE", event, std::to_string(resize.width()) + "x" + std::to_string(resize.height()));
                break;
            }
            case EventType::eWindowMove: {
                const auto& move = static_cast<const events::WindowMoveEvent&>(event);
                logEvent("MOVE", event, "(" + std::to_string(move.x()) + ", " + std::to_string(move.y()) + ")");
                break;
            }
            case EventType::eWindowMinimize:
                logEvent("MINIMIZE", event, "");
                break;
            case EventType::eWindowRestore:
                logEvent("RESTORE", event, "");
                break;
            case EventType::eWindowFocus: {
                const auto& focus = static_cast<const events::WindowFocusEvent&>(event);
                logEvent("FOCUS", event, focus.focused() ? "gained" : "lost");
                break;
            }
            case EventType::eWindowDpiChanged: {
                const auto& dpi = static_cast<const events::WindowDpiChangedEvent&>(event);
                logEvent("DPI", event, "scale=" + std::to_string(dpi.scale()));
                break;
            }
            case EventType::eWindowSafeAreaChanged: {
                const auto& area = static_cast<const events::WindowSafeAreaChangedEvent&>(event);
                logEvent("SAFEAREA",
                         event,
                         "top=" + std::to_string(area.top()) + " bottom=" + std::to_string(area.bottom()));
                break;
            }
            default:
                break;
        }
    }

   private:
    static void logEvent(std::string_view label, const events::Event& event, const std::string& detail) {
        VNE_LOG_INFO << "  <- [" << label << "] window=" << static_cast<std::uint32_t>(event.windowId())
                     << (detail.empty() ? "" : "  ") << detail;
    }

    vne::xwin::examples::WindowControls controls_;
};

}  // namespace

std::unique_ptr<vne::xwin::examples::IExample> createExample() {
    return std::make_unique<WindowStateExample>();
}
