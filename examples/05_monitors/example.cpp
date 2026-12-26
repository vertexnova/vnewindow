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
 * 05_monitors - List the displays and send the window fullscreen to each of them.
 *
 * Controls: 1-9 - cover that monitor, B - switch the digits between fullscreen and borderless,
 * W - back to a window, L - list the monitors again, ESC - quit.
 */

#include "common/describe.h"
#include "common/example_base.h"

#include "vertexnova/xwin/window_manager.h"

#include <vertexnova/events/events.h>
#include <vertexnova/logging/logging.h>

#include <cstdint>

class MonitorsExample final : public vne::xwin::examples::ExampleBase {
   public:
    vne::xwin::examples::ExampleConfig configure() override { return {"05 Monitors", 800, 500}; }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& mgr) override {
        window_ = &window;
        mgr_ = &mgr;
        if (!mgr.getCapabilities().monitors) {
            VNE_LOG_INFO << "This backend does not describe the displays.";
        }
        listMonitors();
        VNE_LOG_INFO << "Controls: 1-9=cover a monitor  B=fullscreen or borderless  W=windowed  L=list  ESC=quit";
        return true;
    }

    void onEvent(const vne::events::Event& event) override {
        using vne::events::EventType;
        using vne::events::KeyCode;
        using vne::xwin::WindowMode;
        if (window_ == nullptr) {
            return;
        }
        if (event.type() == EventType::eWindowResize) {
            VNE_LOG_INFO << "window " << vne::xwin::examples::describe(window_->getWindowMode()) << " "
                         << window_->getWidth() << "x" << window_->getHeight() << ", framebuffer "
                         << window_->getFramebufferWidth() << "x" << window_->getFramebufferHeight();
            return;
        }
        if (event.type() != EventType::eKeyPressed) {
            return;
        }

        const KeyCode key = static_cast<const vne::events::KeyPressedEvent&>(event).keyCode();
        if (key >= KeyCode::e1 && key <= KeyCode::e9) {
            const auto index = static_cast<std::uint32_t>(static_cast<int>(key) - static_cast<int>(KeyCode::e1));
            if (index >= mgr_->getMonitors().size()) {
                VNE_LOG_INFO << "there is no monitor " << index + 1U;
                return;
            }
            const WindowMode mode = is_borderless_ ? WindowMode::eBorderless : WindowMode::eFullscreen;
            VNE_LOG_INFO << "-> " << vne::xwin::examples::describe(mode) << " on monitor " << index + 1U;
            window_->setWindowMode(mode, index);
        } else if (key == KeyCode::eB) {
            is_borderless_ = !is_borderless_;
            VNE_LOG_INFO << "digits now use " << (is_borderless_ ? "borderless" : "fullscreen");
        } else if (key == KeyCode::eW) {
            window_->setWindowMode(WindowMode::eWindowed);
        } else if (key == KeyCode::eL) {
            listMonitors();
        }
    }

    void onShutdown() override {
        window_ = nullptr;
        mgr_ = nullptr;
    }

   private:
    void listMonitors() const {
        const auto monitors = mgr_->getMonitors();
        VNE_LOG_INFO << monitors.size() << " monitor(s)";
        for (const auto& monitor : monitors) {
            const auto& bounds = monitor.bounds;
            const auto& work = monitor.work_area;
            VNE_LOG_INFO << "  " << monitor.index + 1U << ": " << monitor.name
                         << (monitor.is_primary ? " (primary)" : "") << "  " << bounds.size.width << "x"
                         << bounds.size.height << " at (" << bounds.position.x << ", " << bounds.position.y
                         << ")  work area " << work.size.width << "x" << work.size.height << "  scale "
                         << monitor.dpi_scale << "  " << monitor.refresh_rate_hz << " Hz";
        }
    }

    vne::xwin::Window* window_ = nullptr;
    vne::xwin::WindowManager* mgr_ = nullptr;
    bool is_borderless_ = false;
};

std::unique_ptr<vne::xwin::examples::ExampleBase> createExample() {
    return std::make_unique<MonitorsExample>();
}
