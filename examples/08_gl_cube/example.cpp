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
 * 08_gl_cube - A renderer on top of vne::xwin.
 *
 * A spinning cube: drag to turn it, scroll to move closer. The white frame runs along the edge of
 * the framebuffer and the cross follows the pointer, so mistakes in size, DPI scale or coordinates
 * can be seen. The window keys of 03_window_state work here too, to check them against a live
 * swapchain; [V] toggles vsync. The frame time is in the title, and more is logged once a second.
 */

#include "common/example_base.h"
#include "common/gl/cube_view.h"
#include "common/window_controls.h"

#include "vertexnova/xwin/window_manager.h"

#include <vertexnova/events/events.h>
#include <vertexnova/logging/logging.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>

class GlCubeExample final : public vne::xwin::examples::ExampleBase {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        vne::xwin::examples::ExampleConfig config;
        config.title = "08 GL Cube";
        config.width = 960U;
        config.height = 640U;
        config.cap_frame_rate = false;  // vsync sets the pace
        config.owns_rendering = true;
        return config;
    }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& mgr) override {
        view_ = vne::xwin::examples::CubeView::create(mgr.getPrimaryWindow());
        if (!view_) {
            return false;
        }
        view_->setVSync(vsync_);
        controls_.attach(window, mgr.getCapabilities());
        controls_.logHelp();
        VNE_LOG_INFO << "      [V] vsync; drag to turn the cube, scroll to zoom";
        return true;
    }

    bool onFrame(float dt) override {
        controls_.update(dt);

        const auto& window = view_->window();
        if (window->isMinimized() || !window->isVisible()) {
            // Nothing to show, and a swap may not wait here.
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
            return true;
        }

        if (!dragging_) {
            frame_.yaw += dt * kSpinRadiansPerSecond;
        }
        frame_.border_pixels = std::max(2.0F, std::round(3.0F * window->getDpiScale()));
        if (has_pointer_) {
            // The pointer is in window units; the frame is drawn in framebuffer pixels.
            const auto size = window->getSize();
            const auto pixels = window->getFramebufferSize();
            if (size.width != 0U && size.height != 0U) {
                frame_.marker = {pointer_x_ * static_cast<float>(pixels.width) / static_cast<float>(size.width),
                                 pointer_y_ * static_cast<float>(pixels.height) / static_cast<float>(size.height)};
            }
        }
        stats_.add(view_->render(frame_), window->getFramebufferSize());
        updateTitle();
        return true;
    }

    void onEvent(const vne::events::Event& event) override {
        using vne::events::EventType;
        controls_.onEvent(event);

        switch (event.type()) {
            case EventType::eKeyPressed:
                if (static_cast<const vne::events::KeyPressedEvent&>(event).keyCode() == vne::events::KeyCode::eV) {
                    vsync_ = !vsync_;
                    const bool changed = view_ && view_->setVSync(vsync_);
                    VNE_LOG_INFO << "-> vsync " << (vsync_ ? "on" : "off")
                                 << (changed ? "" : "   (decided by the system here)");
                }
                break;
            case EventType::eMouseButtonPressed:
            case EventType::eMouseButtonReleased: {
                const auto& button = static_cast<const vne::events::MouseButtonEvent&>(event);
                if (button.button() == vne::events::MouseButton::eLeft) {
                    dragging_ = event.type() == EventType::eMouseButtonPressed;
                }
                break;
            }
            case EventType::eMouseMoved: {
                const auto& moved = static_cast<const vne::events::MouseMovedEvent&>(event);
                movePointer(static_cast<float>(moved.x()), static_cast<float>(moved.y()));
                break;
            }
            case EventType::eTouchPress: {
                const auto& touch = static_cast<const vne::events::TouchPressEvent&>(event);
                has_pointer_ = false;
                movePointer(static_cast<float>(touch.x()), static_cast<float>(touch.y()));
                dragging_ = true;
                break;
            }
            case EventType::eTouchMove: {
                const auto& touch = static_cast<const vne::events::TouchMoveEvent&>(event);
                movePointer(static_cast<float>(touch.x()), static_cast<float>(touch.y()));
                break;
            }
            case EventType::eTouchRelease:
                dragging_ = false;
                break;
            case EventType::eMouseScrolled: {
                const auto& scroll = static_cast<const vne::events::MouseScrolledEvent&>(event);
                frame_.distance =
                    std::clamp(frame_.distance * std::pow(0.9F, static_cast<float>(scroll.yOffset())), 2.0F, 20.0F);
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
    static constexpr float kSpinRadiansPerSecond = 0.6F;
    static constexpr float kDragRadiansPerUnit = 0.01F;

    void movePointer(float x, float y) {
        if (dragging_ && has_pointer_) {
            frame_.yaw += (x - pointer_x_) * kDragRadiansPerUnit;
            frame_.pitch = std::clamp(frame_.pitch + (y - pointer_y_) * kDragRadiansPerUnit, -1.5F, 1.5F);
        }
        pointer_x_ = x;
        pointer_y_ = y;
        has_pointer_ = true;
    }

    void updateTitle() {
        if (stats_.frameMs() == titled_ms_) {
            return;
        }
        titled_ms_ = stats_.frameMs();
        char title[96];
        std::snprintf(title,
                      sizeof(title),
                      "08 GL Cube - %.2f ms, vsync %s",
                      static_cast<double>(titled_ms_),
                      vsync_ ? "on" : "off");
        view_->window()->setTitle(title);
    }

    std::unique_ptr<vne::xwin::examples::CubeView> view_;
    vne::xwin::examples::WindowControls controls_;
    vne::xwin::examples::CubeFrame frame_;
    float pointer_x_ = 0.0F;
    float pointer_y_ = 0.0F;
    vne::xwin::examples::PerfStats stats_;
    float titled_ms_ = 0.0F;
    bool has_pointer_ = false;
    bool dragging_ = false;
    bool vsync_ = true;
};

std::unique_ptr<vne::xwin::examples::ExampleBase> createExample() {
    return std::make_unique<GlCubeExample>();
}
