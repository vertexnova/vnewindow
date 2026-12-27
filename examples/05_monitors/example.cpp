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
 * @file example.cpp
 *
 * 05_monitors - List the displays and send the window fullscreen to each of them.
 *
 * Controls: 1-9 - cover that monitor, B - switch the digits between fullscreen and borderless,
 * W - back to a window, L - list the monitors again, ESC - quit.
 */

#include "common/describe.h"
#include "common/example.h"
#include "common/example_log.h"

#include "vertexnova/events/events.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_manager.h"

#include <cstdint>
#include <memory>

namespace {

namespace events = vne::events;

class MonitorsExample final : public vne::xwin::examples::IExample {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        return {.title = "05 Monitors", .width = 800U, .height = 500U};
    }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& manager) override {
        window_ = &window;
        manager_ = &manager;
        if (!manager.getCapabilities().monitors) {
            VNE_LOG_INFO << "This backend does not describe the displays.";
        }
        listMonitors();
        VNE_LOG_INFO << "Controls: 1-9=cover a monitor  B=fullscreen or borderless  W=windowed  L=list  ESC=quit";
        return true;
    }

    void onEvent(const events::Event& event) override {
        using events::EventType;
        using events::KeyCode;
        using vne::xwin::WindowMode;
        using vne::xwin::examples::describe;
        if (window_ == nullptr) {
            return;
        }
        if (event.type() == EventType::eWindowResize) {
            VNE_LOG_INFO << "window " << describe(window_->getWindowMode()) << " " << describe(window_->getSize())
                         << ", framebuffer " << describe(window_->getFramebufferSize());
            return;
        }
        if (event.type() != EventType::eKeyPressed) {
            return;
        }

        const KeyCode key = static_cast<const events::KeyPressedEvent&>(event).keyCode();
        if (key >= KeyCode::e1 && key <= KeyCode::e9) {
            const auto index = static_cast<std::uint32_t>(static_cast<int>(key) - static_cast<int>(KeyCode::e1));
            if (index >= manager_->getMonitors().size()) {
                VNE_LOG_INFO << "there is no monitor " << index + 1U;
                return;
            }
            const WindowMode mode = is_borderless_ ? WindowMode::eBorderless : WindowMode::eFullscreen;
            VNE_LOG_INFO << "-> " << describe(mode) << " on monitor " << index + 1U;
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
        manager_ = nullptr;
    }

   private:
    void listMonitors() const {
        const auto monitors = manager_->getMonitors();
        VNE_LOG_INFO << monitors.size() << " monitor(s)";
        for (const auto& monitor : monitors) {
            VNE_LOG_INFO << "  " << vne::xwin::examples::describe(monitor);
        }
    }

    vne::xwin::Window* window_{nullptr};
    vne::xwin::WindowManager* manager_{nullptr};
    bool is_borderless_{false};
};

}  // namespace

std::unique_ptr<vne::xwin::examples::IExample> createExample() {
    return std::make_unique<MonitorsExample>();
}
