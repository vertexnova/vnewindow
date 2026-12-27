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
 * 09_window_options - Options of WindowDescriptor that apply when a window opens.
 *
 * Each number key opens a window that differs from the default in one option:
 *   1 - no title bar and borders   2 - fixed size      3 - size limits, 300x200 to 800x600
 *   4 - starts maximized           5 - always on top   6 - opens without taking the focus
 *
 * C closes the focused option window (the main window stays), ESC quits.
 */

#include "common/example.h"
#include "common/example_log.h"
#include "common/clear_pass.h"

#include "vertexnova/events/events.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_descriptor.h"
#include "vertexnova/xwin/window_factory.h"
#include "vertexnova/xwin/window_manager.h"

#include <cstdint>
#include <map>
#include <memory>

namespace {

namespace events = vne::events;
using vne::xwin::examples::ClearPass;

constexpr vne::xwin::WindowSize kOptionWindowSize{480U, 320U};
constexpr vne::xwin::WindowSize kLimitMinSize{300U, 200U};
constexpr vne::xwin::WindowSize kLimitMaxSize{800U, 600U};

/** Where the first option window opens, and the step between later ones, in window units. */
constexpr int kCascadeOrigin{160};
constexpr int kCascadeStep{40};

/** Windows in one cascade before it starts over at the origin. */
constexpr std::uint32_t kCascadeLength{8U};

class WindowOptionsExample final : public vne::xwin::examples::IExample {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        return {.title = "09 Window Options - press 1 to 6", .width = 640U, .height = 400U};
    }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& manager) override {
        manager_ = &manager;
        main_id_ = window.getId();
        if (!manager.getCapabilities().multiple_windows) {
            VNE_LOG_WARN << "This backend hosts a single window, so there is nothing to open.";
        }
        VNE_LOG_INFO << "Keys: 1=undecorated  2=fixed size  3=size limits  4=maximized  5=on top  6=unfocused";
        VNE_LOG_INFO << "      C=close the focused option window  ESC=quit";
        return true;
    }

    bool onFrame(float /*dt_seconds*/) override {
        for (const auto& [id, pass] : clear_passes_) {
            pass->render();
        }
        return true;
    }

    void onEvent(const events::Event& event) override {
        if (manager_ == nullptr) {
            return;
        }
        if (event.type() == events::EventType::eWindowClose) {
            closeChild(event.windowId());
        } else if (event.type() == events::EventType::eKeyPressed) {
            const events::KeyCode key = static_cast<const events::KeyPressedEvent&>(event).keyCode();
            if (key == events::KeyCode::eC) {
                closeChild(event.windowId());
            } else {
                openWith(key);
            }
        }
    }

    void onShutdown() override {
        clear_passes_.clear();
        manager_ = nullptr;
    }

   private:
    void openWith(events::KeyCode key) {
        const vne::xwin::WindowCapabilities capabilities = manager_->getCapabilities();
        vne::xwin::WindowDescriptor descriptor("", kOptionWindowSize.width, kOptionWindowSize.height);
        bool is_supported = true;

        switch (key) {
            case events::KeyCode::e1:
                descriptor.title = "undecorated";
                descriptor.decorated = false;
                is_supported = capabilities.decorations;
                break;
            case events::KeyCode::e2:
                descriptor.title = "fixed size";
                descriptor.resizable = false;
                is_supported = capabilities.resizable;
                break;
            case events::KeyCode::e3:
                descriptor.title = "size limits, 300x200 to 800x600";
                descriptor.limits.min_size = kLimitMinSize;
                descriptor.limits.max_size = kLimitMaxSize;
                descriptor.limits.has_min_size = true;
                descriptor.limits.has_max_size = true;
                is_supported = capabilities.resizable;
                break;
            case events::KeyCode::e4:
                descriptor.title = "maximized";
                descriptor.mode = vne::xwin::WindowMode::eMaximized;
                is_supported = capabilities.maximize;
                break;
            case events::KeyCode::e5:
                descriptor.title = "always on top";
                descriptor.always_on_top = true;
                is_supported = capabilities.always_on_top;
                break;
            case events::KeyCode::e6:
                descriptor.title = "unfocused";
                descriptor.focused = false;
                break;
            default:
                return;
        }

        if (!is_supported || !capabilities.multiple_windows) {
            VNE_LOG_INFO << descriptor.title << ": not supported by this backend";
            return;
        }
        const int offset = kCascadeStep * static_cast<int>(open_count_++ % kCascadeLength);
        descriptor.position = {kCascadeOrigin + offset, kCascadeOrigin + offset};
        const std::shared_ptr<vne::xwin::Window> window = manager_->openWindow(descriptor);
        if (!window) {
            VNE_LOG_WARN << "openWindow failed: " << vne::xwin::WindowFactory::getLastError();
            return;
        }
        clear_passes_[window->getId()] = std::make_unique<ClearPass>(window);
        VNE_LOG_INFO << "opened: " << descriptor.title;
    }

    void closeChild(events::WindowId id) {
        if (id == main_id_) {
            return;  // The runner owns the main window.
        }
        // The pass holds a context on the window, so it goes first.
        clear_passes_.erase(id);
        manager_->removeWindow(manager_->findWindow(id));
    }

    vne::xwin::WindowManager* manager_{nullptr};
    events::WindowId main_id_{0U};
    std::map<events::WindowId, std::unique_ptr<ClearPass>> clear_passes_;
    std::uint32_t open_count_{0U};
};

}  // namespace

std::unique_ptr<vne::xwin::examples::IExample> createExample() {
    return std::make_unique<WindowOptionsExample>();
}
