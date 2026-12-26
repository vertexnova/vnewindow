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
 * 12_gl_multi_window - Several windows rendering at once, one GL context each.
 *
 * Close any child while the others keep drawing: its context is released first, then the window
 * is removed. Closing the main window ends the example.
 *
 * Controls: N - open a window, C - close the focused window, ESC - quit.
 */

#include "common/example_base.h"
#include "common/gl/cube_view.h"

#include "vertexnova/xwin/window_descriptor.h"
#include "vertexnova/xwin/window_factory.h"
#include "vertexnova/xwin/window_manager.h"

#include <vertexnova/events/events.h>
#include <vertexnova/logging/logging.h>

#include <array>
#include <cstdint>
#include <map>
#include <string>

class GlMultiWindowExample final : public vne::xwin::examples::ExampleBase {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        vne::xwin::examples::ExampleConfig config;
        config.title = "12 GL Multi Window";
        config.width = 640U;
        config.height = 480U;
        config.owns_rendering = true;
        return config;
    }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& mgr) override {
        mgr_ = &mgr;
        main_id_ = window.getId();
        if (!addView(mgr.getPrimaryWindow())) {
            return false;
        }
        if (!mgr.getCapabilities().multiple_windows) {
            VNE_LOG_INFO << "This backend hosts a single window; child windows are skipped.";
            return true;
        }
        openChild();
        openChild();
        VNE_LOG_INFO << "Controls: N=new window  C=close focused  ESC=quit";
        return true;
    }

    bool onFrame(float dt) override {
        seconds_ += dt;
        for (const auto& [id, entry] : views_) {
            const auto& window = entry.view->window();
            if (!window->isOpen() || window->isMinimized()) {
                continue;
            }
            // Each window turns at its own speed over its own color, so a stalled one stands out.
            vne::xwin::examples::CubeFrame frame;
            frame.yaw = seconds_ * (0.4F + 0.3F * static_cast<float>(entry.number % 4U));
            const auto& color = kColors[entry.number % kColors.size()];
            frame.clear_red = color[0];
            frame.clear_green = color[1];
            frame.clear_blue = color[2];
            frame.border_pixels = 2.0F;
            entry.view->render(frame);
        }
        return true;
    }

    void onEvent(const vne::events::Event& event) override {
        using vne::events::EventType;
        if (event.type() == EventType::eWindowClose && event.windowId() != main_id_) {
            removeView(event.windowId());
            return;
        }
        if (event.type() != EventType::eKeyPressed || mgr_ == nullptr) {
            return;
        }
        const auto key = static_cast<const vne::events::KeyPressedEvent&>(event).keyCode();
        if (key == vne::events::KeyCode::eN && mgr_->getCapabilities().multiple_windows) {
            openChild();
        } else if (key == vne::events::KeyCode::eC) {
            if (const auto focused = mgr_->getFocusedWindow()) {
                removeView(focused->getId());
            }
        }
    }

    void onShutdown() override {
        views_.clear();
        mgr_ = nullptr;
    }

   private:
    struct Entry {
        std::unique_ptr<vne::xwin::examples::CubeView> view;
        std::uint32_t number = 0U;
    };

    static constexpr std::array<std::array<float, 3>, 4> kColors = {
        {{0.10F, 0.11F, 0.13F}, {0.22F, 0.10F, 0.12F}, {0.09F, 0.20F, 0.14F}, {0.10F, 0.13F, 0.26F}}};

    bool addView(const std::shared_ptr<vne::xwin::Window>& window) {
        auto view = vne::xwin::examples::CubeView::create(window);
        if (!view) {
            return false;
        }
        view->setVSync(false);  // The loop paces the frames; several waiting swaps would add up.
        views_[window->getId()] = {std::move(view), opened_++};
        return true;
    }

    void openChild() {
        const int number = static_cast<int>(opened_);
        vne::xwin::WindowDescriptor descriptor("12 GL Window " + std::to_string(number), 360U, 270U);
        descriptor.position = {120 + 60 * number, 120 + 60 * number};
        const auto child = mgr_->openWindow(descriptor);
        if (!child) {
            VNE_LOG_WARN << "openWindow failed: " << vne::xwin::WindowFactory::getLastError();
            return;
        }
        if (!addView(child)) {
            mgr_->removeWindow(child);
            return;
        }
        VNE_LOG_INFO << "Opened window " << number << ", " << views_.size() << " rendering";
    }

    void removeView(vne::events::WindowId id) {
        if (mgr_ == nullptr) {
            return;
        }
        const auto window = mgr_->findWindow(id);
        // Release what draws into the window before the window is destroyed.
        views_.erase(id);
        if (window) {
            mgr_->removeWindow(window);
        }
        VNE_LOG_INFO << "Closed a window, " << views_.size() << " rendering";
    }

    vne::xwin::WindowManager* mgr_ = nullptr;
    std::map<vne::events::WindowId, Entry> views_;
    vne::events::WindowId main_id_ = 0U;
    std::uint32_t opened_ = 0U;
    float seconds_ = 0.0F;
};

std::unique_ptr<vne::xwin::examples::ExampleBase> createExample() {
    return std::make_unique<GlMultiWindowExample>();
}
