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
 * 09_gl_multi_viewport - Four views of one spinning cube in one window.
 *
 * Perspective (top left), from above (top right), front (bottom left) and side (bottom right). The view
 * under the pointer gets the frame and the cross; scroll zooms it. Drag turns the perspective view.
 *
 * Controls: 1-4 - show one view alone, 0 - all four, V - vsync, ESC - quit.
 */

#include "common/example_base.h"
#include "common/gl/cube_view.h"

#include "vertexnova/xwin/window_manager.h"

#include <vertexnova/events/events.h>
#include <vertexnova/logging/logging.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>

namespace {

constexpr std::size_t kViewCount = 4U;
constexpr float kQuarterTurn = 1.5707963F;
constexpr float kSpinRadiansPerSecond = 0.6F;
constexpr float kDragRadiansPerUnit = 0.01F;

struct ViewSetup {
    float yaw;    ///< Added to the cube's spin
    float pitch;  ///< Where the camera looks from
    float red, green, blue;
};

constexpr std::array<ViewSetup, kViewCount> kViews = {{
    {0.0F, 0.5F, 0.10F, 0.11F, 0.13F},          // perspective
    {0.0F, 1.0F, 0.13F, 0.11F, 0.10F},          // from above
    {0.0F, 0.0F, 0.10F, 0.13F, 0.11F},          // front
    {kQuarterTurn, 0.0F, 0.11F, 0.10F, 0.14F},  // side
}};

}  // namespace

class GlMultiViewportExample final : public vne::xwin::examples::ExampleBase {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        vne::xwin::examples::ExampleConfig config;
        config.title = "09 GL Multi Viewport";
        config.width = 960U;
        config.height = 640U;
        config.cap_frame_rate = false;  // vsync sets the pace
        config.owns_rendering = true;
        return config;
    }

    bool onInit(vne::xwin::Window& /*window*/, vne::xwin::WindowManager& mgr) override {
        view_ = vne::xwin::examples::CubeView::create(mgr.getPrimaryWindow());
        if (!view_) {
            return false;
        }
        view_->setVSync(vsync_);
        VNE_LOG_INFO << "Controls: 1-4=one view  0=all  V=vsync  drag, scroll  ESC=quit";
        return true;
    }

    bool onFrame(float dt) override {
        const auto& window = view_->window();
        if (window->isMinimized() || !window->isVisible()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
            return true;
        }
        if (!dragging_) {
            spin_ += dt * kSpinRadiansPerSecond;
        }

        const float line = std::max(2.0F, std::round(2.0F * window->getDpiScale()));
        const int hovered = viewUnderPointer();
        std::vector<vne::xwin::examples::CubePane> panes;
        for (std::size_t i = 0; i < kViewCount; ++i) {
            if (solo_ >= 0 && static_cast<std::size_t>(solo_) != i) {
                continue;
            }
            vne::xwin::examples::CubePane pane;
            pane.area = areaOf(i, window->getFramebufferSize());
            pane.frame.yaw = spin_ + kViews[i].yaw + (i == 0U ? turn_yaw_ : 0.0F);
            pane.frame.pitch = kViews[i].pitch + (i == 0U ? turn_pitch_ : 0.0F);
            pane.frame.distance = distance_[i];
            pane.frame.clear_red = kViews[i].red;
            pane.frame.clear_green = kViews[i].green;
            pane.frame.clear_blue = kViews[i].blue;
            if (hovered == static_cast<int>(i)) {
                pane.frame.border_pixels = line;
                const auto pixel = toPixels(pointer_x_, pointer_y_);
                pane.frame.marker = {pixel.x - static_cast<float>(pane.area.x),
                                     pixel.y - static_cast<float>(pane.area.y)};
            }
            panes.push_back(pane);
        }
        stats_.add(view_->render(panes), window->getFramebufferSize());
        return true;
    }

    void onEvent(const vne::events::Event& event) override {
        using vne::events::EventType;
        using vne::events::KeyCode;

        switch (event.type()) {
            case EventType::eKeyPressed: {
                const KeyCode key = static_cast<const vne::events::KeyPressedEvent&>(event).keyCode();
                if (key >= KeyCode::e1 && key <= KeyCode::e4) {
                    solo_ = static_cast<int>(key) - static_cast<int>(KeyCode::e1);
                } else if (key == KeyCode::e0) {
                    solo_ = -1;
                } else if (key == KeyCode::eV && view_) {
                    vsync_ = !vsync_;
                    view_->setVSync(vsync_);
                    VNE_LOG_INFO << "-> vsync " << (vsync_ ? "on" : "off");
                }
                break;
            }
            case EventType::eMouseButtonPressed:
            case EventType::eMouseButtonReleased: {
                const auto& button = static_cast<const vne::events::MouseButtonEvent&>(event);
                if (button.button() == vne::events::MouseButton::eLeft) {
                    dragging_ = event.type() == EventType::eMouseButtonPressed && viewUnderPointer() == 0;
                }
                break;
            }
            case EventType::eMouseMoved: {
                const auto& moved = static_cast<const vne::events::MouseMovedEvent&>(event);
                const auto x = static_cast<float>(moved.x());
                const auto y = static_cast<float>(moved.y());
                if (dragging_) {
                    turn_yaw_ += (x - pointer_x_) * kDragRadiansPerUnit;
                    turn_pitch_ = std::clamp(turn_pitch_ + (y - pointer_y_) * kDragRadiansPerUnit, -1.5F, 1.0F);
                }
                pointer_x_ = x;
                pointer_y_ = y;
                has_pointer_ = true;
                break;
            }
            case EventType::eMouseScrolled: {
                const int hovered = viewUnderPointer();
                if (hovered >= 0) {
                    const auto& scroll = static_cast<const vne::events::MouseScrolledEvent&>(event);
                    float& distance = distance_[static_cast<std::size_t>(hovered)];
                    distance = std::clamp(distance * std::pow(0.9F, static_cast<float>(scroll.yOffset())), 2.0F, 20.0F);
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
    [[nodiscard]] vne::xwin::examples::PaneArea areaOf(std::size_t index, vne::xwin::WindowSize size) const {
        if (solo_ >= 0) {
            return {0U, 0U, size.width, size.height};
        }
        constexpr uint32_t kGap = 2U;
        const uint32_t left = size.width / 2U;
        const uint32_t top = size.height / 2U;
        const bool right = index % 2U == 1U;
        const bool lower = index >= 2U;
        const uint32_t width = right ? size.width - left : left;
        const uint32_t height = lower ? size.height - top : top;
        return {right ? left : 0U,
                lower ? top : 0U,
                width > kGap ? width - kGap : 0U,
                height > kGap ? height - kGap : 0U};
    }

    /** The pointer is in window units; views are laid out in framebuffer pixels. */
    [[nodiscard]] vne::xwin::examples::CubeFrame::Point toPixels(float x, float y) const {
        const auto size = view_->window()->getSize();
        const auto pixels = view_->window()->getFramebufferSize();
        if (size.width == 0U || size.height == 0U) {
            return {x, y};
        }
        return {x * static_cast<float>(pixels.width) / static_cast<float>(size.width),
                y * static_cast<float>(pixels.height) / static_cast<float>(size.height)};
    }

    [[nodiscard]] int viewUnderPointer() const {
        if (!has_pointer_ || !view_) {
            return -1;
        }
        if (solo_ >= 0) {
            return solo_;
        }
        const auto pixel = toPixels(pointer_x_, pointer_y_);
        const auto size = view_->window()->getFramebufferSize();
        const int column = pixel.x < static_cast<float>(size.width) / 2.0F ? 0 : 1;
        const int row = pixel.y < static_cast<float>(size.height) / 2.0F ? 0 : 1;
        return row * 2 + column;
    }

    std::unique_ptr<vne::xwin::examples::CubeView> view_;
    vne::xwin::examples::PerfStats stats_;
    std::array<float, kViewCount> distance_{4.0F, 4.0F, 4.0F, 4.0F};
    float spin_ = 0.6F;
    float turn_yaw_ = 0.0F;
    float turn_pitch_ = 0.0F;
    float pointer_x_ = 0.0F;
    float pointer_y_ = 0.0F;
    int solo_ = -1;  ///< The only view shown, or -1 for all
    bool has_pointer_ = false;
    bool dragging_ = false;
    bool vsync_ = true;
};

std::unique_ptr<vne::xwin::examples::ExampleBase> createExample() {
    return std::make_unique<GlMultiViewportExample>();
}
