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
 * 10_gl_cube - A renderer on top of vne::xwin.
 *
 * A spinning cube: drag to turn it, scroll to move closer. The white frame runs along the edge of
 * the framebuffer and the cross follows the pointer, so mistakes in size, DPI scale or coordinates
 * show. The window keys of 03_window_state work here too, to check them against a live swapchain;
 * [V] toggles vsync. The frame time is in the title, and more is logged once a second.
 */

#include "common/example.h"
#include "common/example_log.h"
#include "common/gl/cube_animation.h"
#include "common/gl/cube_view.h"
#include "common/perf_stats.h"
#include "common/window_controls.h"

#include "vertexnova/events/events.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_manager.h"

#include <array>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <optional>
#include <thread>

namespace {

namespace events = vne::events;
namespace examples = vne::xwin::examples;

class GlCubeExample final : public examples::IExample {
   public:
    examples::ExampleConfig configure() override {
        return {.title = "10 GL Cube",
                .width = 960U,
                .height = 640U,
                .should_cap_frame_rate = false,  // vsync sets the pace
                .has_own_renderer = true};
    }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& manager) override {
        view_ = examples::CubeView::create(manager.getPrimaryWindow());
        if (!view_) {
            return false;
        }
        view_->setVSync(is_vsync_on_);
        controls_.attach(window, manager.getCapabilities());
        examples::WindowControls::logHelp();
        VNE_LOG_INFO << "      [V] vsync; drag to turn the cube, scroll to zoom";
        return true;
    }

    bool onFrame(float dt_seconds) override {
        controls_.update(dt_seconds);

        const auto& window = view_->window();
        if (window->isMinimized() || !window->isVisible()) {
            // Nothing to show, and a swap may block here.
            std::this_thread::sleep_for(examples::kIdlePause);
            return true;
        }
        if (!is_dragging_) {
            frame_.yaw += dt_seconds * examples::kSpinRadiansPerSecond;
        }
        frame_.border_pixels = examples::borderPixelsFor(window->getDpiScale());
        if (pointer_) {
            frame_.marker = examples::toFramebuffer(*window, pointer_->x, pointer_->y);
        }
        stats_.add(view_->render(frame_), window->getFramebufferSize());
        updateTitle();
        return true;
    }

    void onEvent(const events::Event& event) override {
        using events::EventType;
        controls_.onEvent(event);

        switch (event.type()) {
            case EventType::eKeyPressed:
                if (static_cast<const events::KeyPressedEvent&>(event).keyCode() == events::KeyCode::eV) {
                    toggleVSync();
                }
                break;
            case EventType::eMouseButtonPressed:
            case EventType::eMouseButtonReleased: {
                const auto& button = static_cast<const events::MouseButtonEvent&>(event);
                if (button.button() == events::MouseButton::eLeft) {
                    is_dragging_ = event.type() == EventType::eMouseButtonPressed;
                }
                break;
            }
            case EventType::eMouseMoved: {
                const auto& moved = static_cast<const events::MouseMovedEvent&>(event);
                movePointer(static_cast<float>(moved.x()), static_cast<float>(moved.y()));
                break;
            }
            case EventType::eTouchPress: {
                // A new touch starts a drag where it lands, not from the last touch.
                const auto& touch = static_cast<const events::TouchPressEvent&>(event);
                pointer_.reset();
                movePointer(static_cast<float>(touch.x()), static_cast<float>(touch.y()));
                is_dragging_ = true;
                break;
            }
            case EventType::eTouchMove: {
                const auto& touch = static_cast<const events::TouchMoveEvent&>(event);
                movePointer(static_cast<float>(touch.x()), static_cast<float>(touch.y()));
                break;
            }
            case EventType::eTouchRelease:
                is_dragging_ = false;
                break;
            case EventType::eMouseScrolled: {
                const auto& scroll = static_cast<const events::MouseScrolledEvent&>(event);
                frame_.distance = examples::zoomDistance(frame_.distance, static_cast<float>(scroll.yOffset()));
                break;
            }
            default:
                break;
        }
    }

    void onShutdown() override {
        controls_.detach();
        view_.reset();
    }

   private:
    void toggleVSync() {
        is_vsync_on_ = !is_vsync_on_;
        const bool is_applied = view_ && view_->setVSync(is_vsync_on_);
        VNE_LOG_INFO << "-> vsync " << (is_vsync_on_ ? "on" : "off")
                     << (is_applied ? "" : "   (decided by the system here)");
    }

    void movePointer(float x, float y) {
        if (is_dragging_ && pointer_) {
            frame_.yaw += (x - pointer_->x) * examples::kDragRadiansPerUnit;
            frame_.pitch = examples::dragPitch(frame_.pitch, y - pointer_->y);
        }
        pointer_ = examples::CubeFrame::Point{x, y};
    }

    void updateTitle() {
        if (stats_.frameMs() == titled_ms_) {
            return;
        }
        titled_ms_ = stats_.frameMs();
        constexpr std::size_t kTitleCapacity{96U};
        std::array<char, kTitleCapacity> title{};
        std::snprintf(title.data(),
                      title.size(),
                      "10 GL Cube - %.2f ms, vsync %s",
                      static_cast<double>(titled_ms_),
                      is_vsync_on_ ? "on" : "off");
        view_->window()->setTitle(title.data());
    }

    std::unique_ptr<examples::CubeView> view_;
    examples::WindowControls controls_;
    examples::CubeFrame frame_;
    examples::PerfStats stats_;
    std::optional<examples::CubeFrame::Point> pointer_;  ///< In window units, once the pointer has moved
    float titled_ms_{0.0F};
    bool is_dragging_{false};
    bool is_vsync_on_{true};
};

}  // namespace

std::unique_ptr<examples::IExample> createExample() {
    return std::make_unique<GlCubeExample>();
}
