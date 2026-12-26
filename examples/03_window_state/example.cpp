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
 * 03_window_state - Drive every window-state setter and watch what it emits.
 *
 * Each key issues one Window call; every vne::events event that results is logged with the id
 * of the window that produced it. That pairing is the point: it shows, per backend, which state
 * transitions actually surface as events and which are silently applied.
 *
 * Coverage differs by platform and that is expected - mobile and web have no concept of a moved
 * or maximized window. WindowCapabilities says so up front, and each command is checked against it.
 */

#include "common/describe.h"
#include "common/example_base.h"
#include "common/window_controls.h"

#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_manager.h"

#include <vertexnova/events/events.h>
#include <vertexnova/logging/logging.h>

#include <cstdint>
#include <string>

class WindowStateExample final : public vne::xwin::examples::ExampleBase {
   public:
    vne::xwin::examples::ExampleConfig configure() override { return {"03 Window State & Control", 900, 640}; }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& mgr) override {
        const vne::xwin::WindowCapabilities capabilities = mgr.getCapabilities();
        VNE_LOG_INFO << "capabilities " << vne::xwin::examples::describe(capabilities);
        controls_.attach(window, capabilities);
        controls_.logHelp();
        VNE_LOG_INFO << "Each command logs the events it produced; silence means the backend "
                        "applied the change without surfacing one.";
        controls_.logState("startup");
        return true;
    }

    bool onFrame(float dt) override {
        controls_.update(dt);
        return true;
    }

    void onShutdown() override { controls_.detach(); }

    void onEvent(const vne::events::Event& event) override {
        using vne::events::EventType;

        // Commands first, so a key that changes state still logs the event it caused below.
        controls_.onEvent(event);

        switch (event.type()) {
            case EventType::eWindowResize: {
                const auto& e = static_cast<const vne::events::WindowResizeEvent&>(event);
                logEvent("RESIZE", event, std::to_string(e.width()) + "x" + std::to_string(e.height()));
                break;
            }
            case EventType::eWindowMove: {
                const auto& e = static_cast<const vne::events::WindowMoveEvent&>(event);
                logEvent("MOVE", event, "(" + std::to_string(e.x()) + ", " + std::to_string(e.y()) + ")");
                break;
            }
            case EventType::eWindowMinimize:
                logEvent("MINIMIZE", event, "");
                break;
            case EventType::eWindowRestore:
                logEvent("RESTORE", event, "");
                break;
            case EventType::eWindowFocus: {
                const auto& e = static_cast<const vne::events::WindowFocusEvent&>(event);
                logEvent("FOCUS", event, e.focused() ? "gained" : "lost");
                break;
            }
            case EventType::eWindowDpiChanged: {
                const auto& e = static_cast<const vne::events::WindowDpiChangedEvent&>(event);
                logEvent("DPI", event, "scale=" + std::to_string(e.scale()));
                break;
            }
            case EventType::eWindowSafeAreaChanged: {
                const auto& e = static_cast<const vne::events::WindowSafeAreaChangedEvent&>(event);
                logEvent("SAFEAREA", event, "top=" + std::to_string(e.top()) + " bottom=" + std::to_string(e.bottom()));
                break;
            }
            default:
                break;
        }
    }

   private:
    static void logEvent(const char* label, const vne::events::Event& event, const std::string& detail) {
        VNE_LOG_INFO << "  <- [" << label << "] window=" << static_cast<std::uint32_t>(event.windowId())
                     << (detail.empty() ? "" : "  ") << detail;
    }

    vne::xwin::examples::WindowControls controls_;
};

std::unique_ptr<vne::xwin::examples::ExampleBase> createExample() {
    return std::make_unique<WindowStateExample>();
}
