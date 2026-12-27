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
 * 13_gl_transparent - The cube over the desktop.
 *
 * Transparency is requested when the window is created (WindowDescriptor::transparent) and needs a
 * compositor on X11. Up and Down change how much of the background color covers the desktop.
 */

#include "common/example.h"
#include "common/example_log.h"
#include "common/gl/cube_animation.h"
#include "common/gl/cube_view.h"

#include "vertexnova/events/events.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_manager.h"

#include <algorithm>
#include <memory>

namespace {

namespace events = vne::events;
namespace examples = vne::xwin::examples;

/** Change of the background opacity per Up or Down press. */
constexpr float kOpacityStep{0.1F};

constexpr float kBorderPixels{2.0F};

class GlTransparentExample final : public examples::IExample {
   public:
    examples::ExampleConfig configure() override {
        return {.title = "13 GL Transparent",
                .width = 640U,
                .height = 480U,
                .transparent = true,
                .has_own_renderer = true};
    }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& manager) override {
        view_ = examples::CubeView::create(manager.getPrimaryWindow());
        if (!view_) {
            return false;
        }
        view_->setVSync(false);
        frame_.clear_alpha = 0.0F;
        frame_.border_pixels = kBorderPixels;
        if (!window.isTransparent()) {
            VNE_LOG_WARN << "This window system cannot show the desktop through the window.";
            frame_.clear_alpha = 1.0F;
        }
        VNE_LOG_INFO << "Controls: Up/Down=background opacity  ESC=quit";
        return true;
    }

    bool onFrame(float dt_seconds) override {
        frame_.yaw += dt_seconds * examples::kSpinRadiansPerSecond;
        view_->render(frame_);
        return true;
    }

    void onEvent(const events::Event& event) override {
        if (event.type() != events::EventType::eKeyPressed) {
            return;
        }
        const events::KeyCode key = static_cast<const events::KeyPressedEvent&>(event).keyCode();
        float step = 0.0F;
        if (key == events::KeyCode::eUp) {
            step = kOpacityStep;
        } else if (key == events::KeyCode::eDown) {
            step = -kOpacityStep;
        } else {
            return;
        }
        frame_.clear_alpha = std::clamp(frame_.clear_alpha + step, 0.0F, 1.0F);
        VNE_LOG_INFO << "background opacity " << frame_.clear_alpha;
    }

    void onShutdown() override { view_.reset(); }

   private:
    std::unique_ptr<examples::CubeView> view_;
    examples::CubeFrame frame_;
};

}  // namespace

std::unique_ptr<examples::IExample> createExample() {
    return std::make_unique<GlTransparentExample>();
}
