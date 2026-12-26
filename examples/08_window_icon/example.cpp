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
 * 08_window_icon - Change the window icon.
 *
 * Press I: the icon becomes the next colored disc, and the window title names the color. Look for
 * the disc in the title bar, taskbar or Alt-Tab list. Where the examples have OpenGL (Linux and the
 * web), the window is also filled with the same color.
 *
 * GNOME ignores icons that windows set, so there only the window changes color. It takes the icon
 * from an installed .desktop file instead: see install_desktop_entry.sh.
 */

#include "common/example_base.h"
#include "common/window_painter.h"

#include "vertexnova/xwin/window_manager.h"

#include <vertexnova/events/events.h>
#include <vertexnova/logging/logging.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr uint32_t kIconSize = 64U;

struct IconColor {
    const char* name;
    uint8_t red, green, blue;
};

constexpr std::array<IconColor, 3> kIconColors = {{
    {"orange", 249, 115, 22},
    {"green", 64, 178, 90},
    {"blue", 64, 128, 230},
}};

/** A disc on a transparent background, as setWindowIcon() wants it: RGBA8 rows, top row first. */
std::vector<uint8_t> makeDisc(const IconColor& color) {
    constexpr int kCenter = static_cast<int>(kIconSize) / 2;
    constexpr int kRadius = kCenter - 2;
    std::vector<uint8_t> pixels;
    pixels.reserve(static_cast<std::size_t>(kIconSize) * kIconSize * 4U);
    for (int y = -kCenter; y < kCenter; ++y) {
        for (int x = -kCenter; x < kCenter; ++x) {
            const bool is_inside = x * x + y * y <= kRadius * kRadius;
            const uint8_t alpha = is_inside ? 255U : 0U;
            pixels.insert(pixels.end(), {color.red, color.green, color.blue, alpha});
        }
    }
    return pixels;
}

/** GNOME Shell accepts window icons and never shows them. */
bool desktopIgnoresIcons() {
#if defined(__linux__)
    const char* desktop = std::getenv("XDG_CURRENT_DESKTOP");
    return desktop != nullptr && std::string_view(desktop).find("GNOME") != std::string_view::npos;
#else
    return false;
#endif
}

}  // namespace

class WindowIconExample final : public vne::xwin::examples::ExampleBase {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        vne::xwin::examples::ExampleConfig config;
        config.title = "08 Window Icon";
        config.width = 640U;
        config.height = 400U;
        config.owns_rendering = true;
        return config;
    }

    bool onInit(vne::xwin::Window& /*window*/, vne::xwin::WindowManager& mgr) override {
        window_ = mgr.getPrimaryWindow();
        painter_ = std::make_unique<vne::xwin::examples::WindowPainter>(window_);
        if (!mgr.getCapabilities().icon) {
            VNE_LOG_WARN << "This window system has no window icons; only the window changes color.";
        } else if (desktopIgnoresIcons()) {
            VNE_LOG_WARN << "GNOME does not show icons set by a window; only the window changes color. "
                            "install_desktop_entry.sh sets the dock icon.";
        }
        VNE_LOG_INFO << "Controls: I=next icon  ESC=quit";
        showNextIcon();
        return true;
    }

    bool onFrame(float /*dt*/) override {
        painter_->paint();
        return true;
    }

    void onEvent(const vne::events::Event& event) override {
        if (event.type() == vne::events::EventType::eKeyPressed && window_
            && static_cast<const vne::events::KeyPressedEvent&>(event).keyCode() == vne::events::KeyCode::eI) {
            showNextIcon();
        }
    }

    void onShutdown() override {
        painter_.reset();
        window_.reset();
    }

   private:
    void showNextIcon() {
        const IconColor& color = kIconColors[next_++ % kIconColors.size()];
        window_->setWindowIcon(makeDisc(color), kIconSize, kIconSize);
        painter_->setColor(static_cast<float>(color.red) / 255.0F,
                           static_cast<float>(color.green) / 255.0F,
                           static_cast<float>(color.blue) / 255.0F);
        window_->setTitle(std::string("08 Window Icon - ") + color.name + " (I = next)");
        VNE_LOG_INFO << "icon: " << color.name;
    }

    std::shared_ptr<vne::xwin::Window> window_;
    std::unique_ptr<vne::xwin::examples::WindowPainter> painter_;
    std::size_t next_ = 0U;
};

std::unique_ptr<vne::xwin::examples::ExampleBase> createExample() {
    return std::make_unique<WindowIconExample>();
}
