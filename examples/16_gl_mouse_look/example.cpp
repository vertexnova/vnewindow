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
 * 16_gl_mouse_look - Turning the view with a disabled cursor.
 *
 * Click, or press [C], to let the mouse turn the view: WindowCursor::eDisabled hides the pointer and
 * holds it, and the reported position keeps counting past the window edges, so the view never stops
 * turning. [C] again, or switching to another window, gives the pointer back. Scroll to move closer.
 */

#include "common/example.h"
#include "common/example_log.h"
#include "common/gl/cube_animation.h"
#include "common/gl/cube_view.h"

#include "vertexnova/events/events.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_manager.h"

#include <memory>
#include <optional>
#include <thread>

namespace {

namespace events = vne::events;
namespace examples = vne::xwin::examples;

class GlMouseLookExample final : public examples::IExample {
   public:
    examples::ExampleConfig configure() override {
        return {.title = "16 GL Mouse Look",
                .width = 960U,
                .height = 640U,
                .should_cap_frame_rate = false,  // vsync sets the pace
                .has_own_renderer = true};
    }

    bool onInit(vne::xwin::Window& /*window*/, vne::xwin::WindowManager& manager) override {
        view_ = examples::CubeView::create(manager.getPrimaryWindow());
        if (!view_) {
            return false;
        }
        if (!manager.getCapabilities().cursor) {
            VNE_LOG_WARN << "This backend cannot disable the cursor.";
        }
        VNE_LOG_INFO << "Keys: click or [C] look around, [C] free the pointer, scroll to zoom, [Esc] quit";
        return true;
    }

    bool onFrame(float /*dt_seconds*/) override {
        const auto& window = view_->window();
        if (window->isMinimized() || !window->isVisible()) {
            // Nothing to show, and a swap may block here.
            std::this_thread::sleep_for(examples::kIdlePause);
            return true;
        }
        frame_.border_pixels = examples::borderPixelsFor(window->getDpiScale());
        static_cast<void>(view_->render(frame_));
        return true;
    }

    void onEvent(const events::Event& event) override {
        using events::EventType;
        switch (event.type()) {
            case EventType::eKeyPressed:
                if (static_cast<const events::KeyPressedEvent&>(event).keyCode() == events::KeyCode::eC) {
                    setLooking(!isLooking());
                }
                break;
            case EventType::eMouseButtonPressed:
                if (!isLooking()) {
                    setLooking(true);
                }
                break;
            case EventType::eWindowFocus:
                last_position_.reset();  // the pointer was free in between
                break;
            case EventType::eMouseMoved: {
                const auto& moved = static_cast<const events::MouseMovedEvent&>(event);
                look({moved.x(), moved.y()});
                break;
            }
            case EventType::eMouseScrolled: {
                const auto& scroll = static_cast<const events::MouseScrolledEvent&>(event);
                frame_.distance = examples::zoomDistance(frame_.distance, static_cast<float>(scroll.yOffset()));
                break;
            }
            default:
                break;
        }
    }

    void onShutdown() override { view_.reset(); }

   private:
    struct Position {
        double x{0.0};
        double y{0.0};
    };

    [[nodiscard]] bool isLooking() const {
        return view_ && view_->window()->getCursor() == vne::xwin::WindowCursor::eDisabled;
    }

    void setLooking(bool enabled) {
        view_->window()->setCursor(enabled ? vne::xwin::WindowCursor::eDisabled : vne::xwin::WindowCursor::eNormal);
        last_position_.reset();
        VNE_LOG_INFO << (enabled ? "-> looking around" : "-> pointer is free");
    }

    void look(const Position& position) {
        if (isLooking() && last_position_) {
            frame_.yaw += static_cast<float>(position.x - last_position_->x) * examples::kDragRadiansPerUnit;
            frame_.pitch = examples::dragPitch(frame_.pitch, static_cast<float>(position.y - last_position_->y));
        }
        last_position_ = position;
    }

    std::unique_ptr<examples::CubeView> view_;
    examples::CubeFrame frame_;
    std::optional<Position> last_position_;  ///< Empty when the next position starts a new movement
};

}  // namespace

std::unique_ptr<examples::IExample> createExample() {
    return std::make_unique<GlMouseLookExample>();
}
