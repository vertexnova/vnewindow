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
 * 12_gl_multi_window - Several windows rendering at once, one GL context each.
 *
 * Close any child while the others keep drawing: its context is released first, then the window
 * is removed. Closing the main window ends the example.
 *
 * Controls: N - open a window, C - close the focused window, ESC - quit.
 */

#include "common/example.h"
#include "common/example_log.h"
#include "common/gl/cube_view.h"

#include "vertexnova/events/events.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_descriptor.h"
#include "vertexnova/xwin/window_factory.h"
#include "vertexnova/xwin/window_manager.h"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>

namespace {

namespace events = vne::events;
namespace examples = vne::xwin::examples;

constexpr vne::xwin::WindowSize kChildSize{360U, 270U};

/** Where children cascade from, and the step between them, in window units. */
constexpr int kCascadeOrigin{120};
constexpr int kCascadeStep{60};

/** Spin of window n: kBaseSpin + kSpinStep * (n % kSpinVariants) radians per second. */
constexpr float kBaseSpin{0.4F};
constexpr float kSpinStep{0.3F};
constexpr std::uint32_t kSpinVariants{4U};

constexpr float kBorderPixels{2.0F};

struct ClearColor {
    float red{0.0F};
    float green{0.0F};
    float blue{0.0F};
};

constexpr std::array<ClearColor, 4> kColors{{
    {.red = 0.10F, .green = 0.11F, .blue = 0.13F},
    {.red = 0.22F, .green = 0.10F, .blue = 0.12F},
    {.red = 0.09F, .green = 0.20F, .blue = 0.14F},
    {.red = 0.10F, .green = 0.13F, .blue = 0.26F},
}};

class GlMultiWindowExample final : public examples::IExample {
   public:
    examples::ExampleConfig configure() override {
        return {.title = "12 GL Multi Window", .width = 640U, .height = 480U, .has_own_renderer = true};
    }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& manager) override {
        manager_ = &manager;
        main_id_ = window.getId();
        if (!addView(manager.getPrimaryWindow())) {
            return false;
        }
        if (!manager.getCapabilities().multiple_windows) {
            VNE_LOG_INFO << "This backend hosts a single window; child windows are skipped.";
            return true;
        }
        openChild();
        openChild();
        VNE_LOG_INFO << "Controls: N=new window  C=close focused  ESC=quit";
        return true;
    }

    bool onFrame(float dt_seconds) override {
        if (should_quit_) {
            return false;
        }
        seconds_ += dt_seconds;
        for (const auto& [id, entry] : views_) {
            const auto& window = entry.view->window();
            if (!window->isOpen() || window->isMinimized()) {
                continue;
            }
            // Each window turns at its own speed over its own color, so a stalled one stands out.
            const ClearColor& color = kColors[entry.number % kColors.size()];
            examples::CubeFrame frame;
            frame.yaw = seconds_ * (kBaseSpin + kSpinStep * static_cast<float>(entry.number % kSpinVariants));
            frame.clear_red = color.red;
            frame.clear_green = color.green;
            frame.clear_blue = color.blue;
            frame.border_pixels = kBorderPixels;
            entry.view->render(frame);
        }
        return true;
    }

    void onEvent(const events::Event& event) override {
        using events::EventType;
        if (manager_ == nullptr) {
            return;
        }
        if (event.type() == EventType::eWindowClose) {
            // The runner ends the example when the main window closes.
            if (event.windowId() != main_id_) {
                removeView(event.windowId());
            }
            return;
        }
        if (event.type() != EventType::eKeyPressed) {
            return;
        }
        const events::KeyCode key = static_cast<const events::KeyPressedEvent&>(event).keyCode();
        if (key == events::KeyCode::eN && manager_->getCapabilities().multiple_windows) {
            openChild();
        } else if (key == events::KeyCode::eC) {
            closeFocused();
        }
    }

    void onShutdown() override {
        views_.clear();
        manager_ = nullptr;
    }

   private:
    struct Entry {
        std::unique_ptr<examples::CubeView> view;
        std::uint32_t number{0U};
    };

    [[nodiscard]] bool addView(const std::shared_ptr<vne::xwin::Window>& window) {
        std::unique_ptr<examples::CubeView> view = examples::CubeView::create(window);
        if (!view) {
            return false;
        }
        view->setVSync(false);  // The loop paces the frames; several waiting swaps would add up.
        views_[window->getId()] = Entry{.view = std::move(view), .number = open_count_++};
        return true;
    }

    void openChild() {
        const int number = static_cast<int>(open_count_);
        vne::xwin::WindowDescriptor descriptor("12 GL Window " + std::to_string(number),
                                               kChildSize.width,
                                               kChildSize.height);
        descriptor.position = {kCascadeOrigin + kCascadeStep * number, kCascadeOrigin + kCascadeStep * number};
        const std::shared_ptr<vne::xwin::Window> child = manager_->openWindow(descriptor);
        if (!child) {
            VNE_LOG_WARN << "openWindow failed: " << vne::xwin::WindowFactory::getLastError();
            return;
        }
        if (!addView(child)) {
            manager_->removeWindow(child);
            return;
        }
        VNE_LOG_INFO << "Opened window " << number << ", " << views_.size() << " rendering";
    }

    void closeFocused() {
        const std::shared_ptr<vne::xwin::Window> focused = manager_->getFocusedWindow();
        if (!focused) {
            return;
        }
        if (focused->getId() == main_id_) {
            // The runner still uses the main window, so the example ends instead of removing it.
            VNE_LOG_INFO << "Closing the main window - the example exits.";
            should_quit_ = true;
            return;
        }
        removeView(focused->getId());
    }

    void removeView(events::WindowId id) {
        const std::shared_ptr<vne::xwin::Window> window = manager_->findWindow(id);
        // The view holds a context on the window, so it goes first.
        views_.erase(id);
        if (window) {
            manager_->removeWindow(window);
        }
        VNE_LOG_INFO << "Closed a window, " << views_.size() << " rendering";
    }

    vne::xwin::WindowManager* manager_{nullptr};
    std::map<events::WindowId, Entry> views_;
    events::WindowId main_id_{0U};
    std::uint32_t open_count_{0U};
    float seconds_{0.0F};
    bool should_quit_{false};
};

}  // namespace

std::unique_ptr<examples::IExample> createExample() {
    return std::make_unique<GlMultiWindowExample>();
}
