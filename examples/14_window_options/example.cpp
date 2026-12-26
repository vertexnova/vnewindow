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
 * 14_window_options - Options of WindowDescriptor that apply when a window opens.
 *
 * Each number key opens a window that differs from the default in one option:
 *   1 - no title bar and borders   2 - fixed size      3 - size limits, 300x200 to 800x600
 *   4 - starts maximized           5 - always on top   6 - opens without taking the focus
 *
 * C closes the focused window, ESC quits.
 */

#include "common/example_base.h"
#include "common/window_painter.h"

#include "vertexnova/xwin/window_descriptor.h"
#include "vertexnova/xwin/window_factory.h"
#include "vertexnova/xwin/window_manager.h"

#include <vertexnova/events/events.h>
#include <vertexnova/logging/logging.h>

#include <cstdint>
#include <map>
#include <string>

class WindowOptionsExample final : public vne::xwin::examples::ExampleBase {
   public:
    vne::xwin::examples::ExampleConfig configure() override { return {"14 Window Options - press 1 to 6", 640, 400}; }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& mgr) override {
        mgr_ = &mgr;
        main_id_ = window.getId();
        if (!mgr.getCapabilities().multiple_windows) {
            VNE_LOG_WARN << "This backend hosts a single window, so there is nothing to open.";
        }
        VNE_LOG_INFO << "Keys: 1=undecorated  2=fixed size  3=size limits  4=maximized  5=on top  6=unfocused";
        VNE_LOG_INFO << "      C=close the focused window  ESC=quit";
        return true;
    }

    bool onFrame(float /*dt*/) override {
        for (const auto& [id, painter] : painters_) {
            painter->paint();
        }
        return true;
    }

    void onEvent(const vne::events::Event& event) override {
        using vne::events::EventType;
        using vne::events::KeyCode;
        if (mgr_ == nullptr) {
            return;
        }
        if (event.type() == EventType::eWindowClose) {
            closeChild(event.windowId());
        } else if (event.type() == EventType::eKeyPressed) {
            const KeyCode key = static_cast<const vne::events::KeyPressedEvent&>(event).keyCode();
            if (key == KeyCode::eC) {
                closeChild(event.windowId());
            } else {
                openWith(key);
            }
        }
    }

    void onShutdown() override {
        painters_.clear();
        mgr_ = nullptr;
    }

   private:
    void openWith(vne::events::KeyCode key) {
        using vne::events::KeyCode;
        const vne::xwin::WindowCapabilities caps = mgr_->getCapabilities();
        vne::xwin::WindowDescriptor descriptor("", 480U, 320U);
        bool is_supported = true;

        switch (key) {
            case KeyCode::e1:
                descriptor.title = "undecorated";
                descriptor.decorated = false;
                is_supported = caps.decorations;
                break;
            case KeyCode::e2:
                descriptor.title = "fixed size";
                descriptor.resizable = false;
                is_supported = caps.resizable;
                break;
            case KeyCode::e3:
                descriptor.title = "size limits, 300x200 to 800x600";
                descriptor.limits.min_size = {300U, 200U};
                descriptor.limits.max_size = {800U, 600U};
                descriptor.limits.has_min_size = true;
                descriptor.limits.has_max_size = true;
                is_supported = caps.resizable;
                break;
            case KeyCode::e4:
                descriptor.title = "maximized";
                descriptor.mode = vne::xwin::WindowMode::eMaximized;
                is_supported = caps.maximize;
                break;
            case KeyCode::e5:
                descriptor.title = "always on top";
                descriptor.always_on_top = true;
                is_supported = caps.always_on_top;
                break;
            case KeyCode::e6:
                descriptor.title = "unfocused";
                descriptor.focused = false;
                break;
            default:
                return;
        }

        if (!is_supported || !caps.multiple_windows) {
            VNE_LOG_INFO << descriptor.title << ": not supported by this backend";
            return;
        }
        const int offset = 40 * static_cast<int>(opened_++ % 8U);
        descriptor.position = {160 + offset, 160 + offset};
        const auto window = mgr_->openWindow(descriptor);
        if (!window) {
            VNE_LOG_WARN << "openWindow failed: " << vne::xwin::WindowFactory::getLastError();
            return;
        }
        painters_[window->getId()] = std::make_unique<vne::xwin::examples::WindowPainter>(window);
        VNE_LOG_INFO << "opened: " << descriptor.title;
    }

    void closeChild(vne::events::WindowId id) {
        if (id == main_id_) {
            return;  // left to the runner
        }
        // Release what draws into the window before the window is destroyed.
        painters_.erase(id);
        mgr_->removeWindow(mgr_->findWindow(id));
    }

    vne::xwin::WindowManager* mgr_ = nullptr;
    vne::events::WindowId main_id_ = 0U;
    std::map<vne::events::WindowId, std::unique_ptr<vne::xwin::examples::WindowPainter>> painters_;
    std::uint32_t opened_ = 0U;
};

std::unique_ptr<vne::xwin::examples::ExampleBase> createExample() {
    return std::make_unique<WindowOptionsExample>();
}
