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
 * 11_gl_multi_viewport - Four views of one spinning cube in one window.
 *
 * Perspective (top left), from above (top right), front (bottom left) and side (bottom right). The
 * view under the pointer gets the frame and the cross; scroll zooms it. Drag turns the perspective
 * view.
 *
 * Controls: 1-4 - show one view alone, 0 - all four, V - vsync, ESC - quit.
 */

#include "common/example.h"
#include "common/example_log.h"
#include "common/gl/cube_animation.h"
#include "common/gl/cube_view.h"
#include "common/perf_stats.h"

#include "vertexnova/events/events.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_manager.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <thread>
#include <vector>

namespace {

namespace events = vne::events;
namespace examples = vne::xwin::examples;

constexpr std::size_t kViewCount{4U};
constexpr std::size_t kPerspectiveView{0U};
constexpr float kQuarterTurn{1.5707963F};

/** The perspective view tilts up less than the others, so the cube never fills it from above. */
constexpr float kPerspectiveMaxPitch{1.0F};

/** Width of the frame around the hovered view, in points. */
constexpr float kHoverBorderPoints{2.0F};

/** Pixels between two views, where the black background shows as a dividing line. */
constexpr std::uint32_t kViewGap{2U};

constexpr float kStartDistance{4.0F};

struct ViewSetup {
    float yaw{0.0F};    ///< Added to the cube's spin
    float pitch{0.0F};  ///< Where the camera looks from
    float red{0.0F};
    float green{0.0F};
    float blue{0.0F};
};

constexpr std::array<ViewSetup, kViewCount> kViews{{
    {.yaw = 0.0F, .pitch = 0.5F, .red = 0.10F, .green = 0.11F, .blue = 0.13F},          // perspective
    {.yaw = 0.0F, .pitch = 1.0F, .red = 0.13F, .green = 0.11F, .blue = 0.10F},          // from above
    {.yaw = 0.0F, .pitch = 0.0F, .red = 0.10F, .green = 0.13F, .blue = 0.11F},          // front
    {.yaw = kQuarterTurn, .pitch = 0.0F, .red = 0.11F, .green = 0.10F, .blue = 0.14F},  // side
}};

class GlMultiViewportExample final : public examples::IExample {
   public:
    examples::ExampleConfig configure() override {
        return {.title = "11 GL Multi Viewport",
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
        view_->setVSync(is_vsync_on_);
        VNE_LOG_INFO << "Controls: 1-4=one view  0=all  V=vsync  drag, scroll  ESC=quit";
        return true;
    }

    bool onFrame(float dt_seconds) override {
        const auto& window = view_->window();
        if (window->isMinimized() || !window->isVisible()) {
            std::this_thread::sleep_for(examples::kIdlePause);
            return true;
        }
        if (!is_dragging_) {
            spin_ += dt_seconds * examples::kSpinRadiansPerSecond;
        }

        const float border = examples::borderPixelsFor(window->getDpiScale(), kHoverBorderPoints);
        const std::optional<std::size_t> hovered = viewUnderPointer();
        const vne::xwin::WindowSize framebuffer = window->getFramebufferSize();
        std::vector<examples::CubePane> panes;
        panes.reserve(kViewCount);
        for (std::size_t index = 0U; index < kViewCount; ++index) {
            if (solo_ && *solo_ != index) {
                continue;
            }
            const bool is_perspective = index == kPerspectiveView;
            examples::CubePane pane;
            pane.area = areaOf(index, framebuffer);
            pane.frame.yaw = spin_ + kViews[index].yaw + (is_perspective ? turn_yaw_ : 0.0F);
            pane.frame.pitch = kViews[index].pitch + (is_perspective ? turn_pitch_ : 0.0F);
            pane.frame.distance = distances_[index];
            pane.frame.clear_red = kViews[index].red;
            pane.frame.clear_green = kViews[index].green;
            pane.frame.clear_blue = kViews[index].blue;
            if (hovered == index && pointer_) {
                pane.frame.border_pixels = border;
                const examples::CubeFrame::Point pixel = examples::toFramebuffer(*window, pointer_->x, pointer_->y);
                pane.frame.marker = examples::CubeFrame::Point{pixel.x - static_cast<float>(pane.area.x),
                                                               pixel.y - static_cast<float>(pane.area.y)};
            }
            panes.push_back(pane);
        }
        stats_.add(view_->render(panes), framebuffer);
        return true;
    }

    void onEvent(const events::Event& event) override {
        using events::EventType;
        using events::KeyCode;

        switch (event.type()) {
            case EventType::eKeyPressed: {
                const KeyCode key = static_cast<const events::KeyPressedEvent&>(event).keyCode();
                if (key >= KeyCode::e1 && key <= KeyCode::e4) {
                    solo_ = static_cast<std::size_t>(static_cast<int>(key) - static_cast<int>(KeyCode::e1));
                } else if (key == KeyCode::e0) {
                    solo_.reset();
                } else if (key == KeyCode::eV && view_) {
                    is_vsync_on_ = !is_vsync_on_;
                    view_->setVSync(is_vsync_on_);
                    VNE_LOG_INFO << "-> vsync " << (is_vsync_on_ ? "on" : "off");
                }
                break;
            }
            case EventType::eMouseButtonPressed:
            case EventType::eMouseButtonReleased: {
                const auto& button = static_cast<const events::MouseButtonEvent&>(event);
                if (button.button() == events::MouseButton::eLeft) {
                    is_dragging_ =
                        event.type() == EventType::eMouseButtonPressed && viewUnderPointer() == kPerspectiveView;
                }
                break;
            }
            case EventType::eMouseMoved: {
                const auto& moved = static_cast<const events::MouseMovedEvent&>(event);
                const auto x = static_cast<float>(moved.x());
                const auto y = static_cast<float>(moved.y());
                if (is_dragging_ && pointer_) {
                    turn_yaw_ += (x - pointer_->x) * examples::kDragRadiansPerUnit;
                    turn_pitch_ =
                        examples::dragPitch(turn_pitch_, y - pointer_->y, -examples::kMaxPitch, kPerspectiveMaxPitch);
                }
                pointer_ = examples::CubeFrame::Point{x, y};
                break;
            }
            case EventType::eMouseScrolled: {
                if (const std::optional<std::size_t> hovered = viewUnderPointer(); hovered) {
                    const auto& scroll = static_cast<const events::MouseScrolledEvent&>(event);
                    float& distance = distances_[*hovered];
                    distance = examples::zoomDistance(distance, static_cast<float>(scroll.yOffset()));
                }
                break;
            }
            default:
                break;
        }
    }

    void onShutdown() override { view_.reset(); }

   private:
    /** A quarter of the framebuffer, or all of it when one view is shown alone. */
    [[nodiscard]] examples::PaneArea areaOf(std::size_t index, vne::xwin::WindowSize size) const {
        if (solo_) {
            return {.x = 0U, .y = 0U, .width = size.width, .height = size.height};
        }
        const std::uint32_t left_width = size.width / 2U;
        const std::uint32_t top_height = size.height / 2U;
        const bool is_right = index % 2U == 1U;
        const bool is_lower = index >= 2U;
        const std::uint32_t width = is_right ? size.width - left_width : left_width;
        const std::uint32_t height = is_lower ? size.height - top_height : top_height;
        return {.x = is_right ? left_width : 0U,
                .y = is_lower ? top_height : 0U,
                .width = width > kViewGap ? width - kViewGap : 0U,
                .height = height > kViewGap ? height - kViewGap : 0U};
    }

    [[nodiscard]] std::optional<std::size_t> viewUnderPointer() const {
        if (!pointer_ || !view_) {
            return std::nullopt;
        }
        if (solo_) {
            return solo_;
        }
        const examples::CubeFrame::Point pixel = examples::toFramebuffer(*view_->window(), pointer_->x, pointer_->y);
        const vne::xwin::WindowSize size = view_->window()->getFramebufferSize();
        const std::size_t column = pixel.x < static_cast<float>(size.width) / 2.0F ? 0U : 1U;
        const std::size_t row = pixel.y < static_cast<float>(size.height) / 2.0F ? 0U : 1U;
        return row * 2U + column;
    }

    std::unique_ptr<examples::CubeView> view_;
    examples::PerfStats stats_;
    std::array<float, kViewCount> distances_{kStartDistance, kStartDistance, kStartDistance, kStartDistance};
    std::optional<examples::CubeFrame::Point> pointer_;  ///< In window units, once the pointer has moved
    std::optional<std::size_t> solo_;                    ///< The only view shown, or all when empty
    float spin_{examples::kSpinRadiansPerSecond};
    float turn_yaw_{0.0F};
    float turn_pitch_{0.0F};
    bool is_dragging_{false};
    bool is_vsync_on_{true};
};

}  // namespace

std::unique_ptr<examples::IExample> createExample() {
    return std::make_unique<GlMultiViewportExample>();
}
