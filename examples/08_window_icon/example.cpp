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
 * 08_window_icon - Change the window icon.
 *
 * Press I: the icon becomes the next colored disc, and the window title names the color. Look for
 * the disc in the title bar, taskbar or Alt-Tab list. Where the examples have OpenGL, the window is
 * also filled with the same color.
 *
 * GNOME ignores icons that windows set, so there only the window changes color. It takes the icon
 * from an installed .desktop file instead: see install_desktop_entry.sh.
 */

#include "common/example.h"
#include "common/example_log.h"
#include "common/clear_pass.h"

#include "vertexnova/events/events.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_manager.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace events = vne::events;
using vne::xwin::examples::ClearPass;

constexpr std::uint32_t kIconSize{64U};

/** Transparent pixels between the disc and the icon's edge. */
constexpr int kIconMargin{2};

constexpr std::size_t kBytesPerPixel{4U};
constexpr float kMaxChannel{255.0F};

struct IconColor {
    std::string_view name;
    std::uint8_t red{0U};
    std::uint8_t green{0U};
    std::uint8_t blue{0U};
};

constexpr std::array<IconColor, 3> kIconColors{{
    {.name = "orange", .red = 249U, .green = 115U, .blue = 22U},
    {.name = "green", .red = 64U, .green = 178U, .blue = 90U},
    {.name = "blue", .red = 64U, .green = 128U, .blue = 230U},
}};

/** A disc on a transparent background, as setWindowIcon() wants it: RGBA8 rows, top row first. */
[[nodiscard]] std::vector<std::uint8_t> createDisc(const IconColor& color) {
    constexpr int kCenter = static_cast<int>(kIconSize) / 2;
    constexpr int kRadius = kCenter - kIconMargin;
    constexpr std::uint8_t kOpaque{255U};
    constexpr std::uint8_t kTransparent{0U};
    std::vector<std::uint8_t> pixels;
    pixels.reserve(static_cast<std::size_t>(kIconSize) * kIconSize * kBytesPerPixel);
    for (int y = -kCenter; y < kCenter; ++y) {
        for (int x = -kCenter; x < kCenter; ++x) {
            const bool is_inside = x * x + y * y <= kRadius * kRadius;
            pixels.insert(pixels.end(), {color.red, color.green, color.blue, is_inside ? kOpaque : kTransparent});
        }
    }
    return pixels;
}

/** GNOME Shell accepts window icons and never shows them. */
[[nodiscard]] bool desktopIgnoresIcons() {
#if defined(__linux__)
    const char* desktop = std::getenv("XDG_CURRENT_DESKTOP");
    return desktop != nullptr && std::string_view(desktop).find("GNOME") != std::string_view::npos;
#else
    return false;
#endif
}

class WindowIconExample final : public vne::xwin::examples::IExample {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        return {.title = "08 Window Icon", .width = 640U, .height = 400U, .has_own_renderer = true};
    }

    bool onInit(vne::xwin::Window& /*window*/, vne::xwin::WindowManager& manager) override {
        window_ = manager.getPrimaryWindow();
        clear_pass_ = std::make_unique<ClearPass>(window_);
        if (!manager.getCapabilities().icon) {
            VNE_LOG_WARN << "This window system has no window icons; only the window changes color.";
        } else if (desktopIgnoresIcons()) {
            VNE_LOG_WARN << "GNOME does not show icons set by a window; only the window changes color. "
                            "install_desktop_entry.sh sets the dock icon.";
        }
        VNE_LOG_INFO << "Controls: I=next icon  ESC=quit";
        showNextIcon();
        return true;
    }

    bool onFrame(float /*dt_seconds*/) override {
        clear_pass_->render();
        return true;
    }

    void onEvent(const events::Event& event) override {
        if (event.type() == events::EventType::eKeyPressed && window_
            && static_cast<const events::KeyPressedEvent&>(event).keyCode() == events::KeyCode::eI) {
            showNextIcon();
        }
    }

    void onShutdown() override {
        clear_pass_.reset();
        window_.reset();
    }

   private:
    void showNextIcon() {
        const IconColor& color = kIconColors[next_index_++ % kIconColors.size()];
        window_->setWindowIcon(createDisc(color), kIconSize, kIconSize);
        clear_pass_->setColor(static_cast<float>(color.red) / kMaxChannel,
                              static_cast<float>(color.green) / kMaxChannel,
                              static_cast<float>(color.blue) / kMaxChannel);
        window_->setTitle("08 Window Icon - " + std::string{color.name} + " (I = next)");
        VNE_LOG_INFO << "icon: " << color.name;
    }

    std::shared_ptr<vne::xwin::Window> window_;
    std::unique_ptr<ClearPass> clear_pass_;
    std::size_t next_index_{0U};
};

}  // namespace

std::unique_ptr<vne::xwin::examples::IExample> createExample() {
    return std::make_unique<WindowIconExample>();
}
