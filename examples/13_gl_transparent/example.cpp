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
 * 13_gl_transparent - The cube over the desktop.
 *
 * Transparency is requested when the window is created (WindowDescriptor::transparent) and needs
 * a compositor on X11. Up and Down change how much of the background color covers the desktop.
 */

#include "common/example_base.h"
#include "common/gl/cube_view.h"

#include "vertexnova/xwin/window_manager.h"

#include <vertexnova/events/events.h>
#include <vertexnova/logging/logging.h>

#include <algorithm>

class GlTransparentExample final : public vne::xwin::examples::ExampleBase {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        vne::xwin::examples::ExampleConfig config;
        config.title = "13 GL Transparent";
        config.width = 640U;
        config.height = 480U;
        config.transparent = true;
        config.owns_rendering = true;
        return config;
    }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& mgr) override {
        view_ = vne::xwin::examples::CubeView::create(mgr.getPrimaryWindow());
        if (!view_) {
            return false;
        }
        view_->setVSync(false);
        frame_.clear_alpha = 0.0F;
        frame_.border_pixels = 2.0F;
        if (!window.isTransparent()) {
            VNE_LOG_WARN << "This window system cannot show the desktop through the window.";
            frame_.clear_alpha = 1.0F;
        }
        VNE_LOG_INFO << "Controls: Up/Down=background opacity  ESC=quit";
        return true;
    }

    bool onFrame(float dt) override {
        frame_.yaw += dt * 0.6F;
        view_->render(frame_);
        return true;
    }

    void onEvent(const vne::events::Event& event) override {
        if (event.type() != vne::events::EventType::eKeyPressed) {
            return;
        }
        const auto key = static_cast<const vne::events::KeyPressedEvent&>(event).keyCode();
        const float step = key == vne::events::KeyCode::eUp ? 0.1F : key == vne::events::KeyCode::eDown ? -0.1F : 0.0F;
        if (step != 0.0F) {
            frame_.clear_alpha = std::clamp(frame_.clear_alpha + step, 0.0F, 1.0F);
            VNE_LOG_INFO << "background opacity " << frame_.clear_alpha;
        }
    }

    void onShutdown() override { view_.reset(); }

   private:
    std::unique_ptr<vne::xwin::examples::CubeView> view_;
    vne::xwin::examples::CubeFrame frame_;
};

std::unique_ptr<vne::xwin::examples::ExampleBase> createExample() {
    return std::make_unique<GlTransparentExample>();
}
