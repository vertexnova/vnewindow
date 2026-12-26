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
 * 06_clipboard_icon - Copy and paste text, and change the window icon.
 *
 * Controls: C - copy a line of text, V - paste (show what the clipboard holds), I - next icon,
 * ESC - quit. Copy here and paste in another application, and the other way round.
 *
 * The icon is a colored disc in the title bar, taskbar or Alt-Tab list. GNOME ignores icons that
 * windows set and takes them from an installed .desktop file: see install_desktop_entry.sh.
 */

#include "common/describe.h"
#include "common/example_base.h"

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

class ClipboardIconExample final : public vne::xwin::examples::ExampleBase {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        return {"06 Clipboard and Icon - C copy, V paste, I icon", 640, 400};
    }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& mgr) override {
        window_ = &window;
        mgr_ = &mgr;
        VNE_LOG_INFO << "capabilities " << vne::xwin::examples::describe(mgr.getCapabilities());
        if (desktopIgnoresIcons()) {
            VNE_LOG_INFO << "GNOME takes icons from .desktop files; install_desktop_entry.sh writes one";
        }
        window.setWindowIcon(makeDisc(kIconColors[icon_++]), kIconSize, kIconSize);
        VNE_LOG_INFO << "Controls: C=copy  V=paste  I=next icon  ESC=quit";
        return true;
    }

    void onEvent(const vne::events::Event& event) override {
        using vne::events::KeyCode;
        if (event.type() != vne::events::EventType::eKeyPressed || mgr_ == nullptr) {
            return;
        }
        const KeyCode key = static_cast<const vne::events::KeyPressedEvent&>(event).keyCode();
        const bool has_clipboard = mgr_->getCapabilities().clipboard;
        if (key == KeyCode::eC) {
            const std::string text = "vne::xwin clipboard sample " + std::to_string(++copies_);
            mgr_->setClipboardText(text);
            window_->setTitle("Copied: " + text);
            VNE_LOG_INFO << "copied \"" << text << "\"" << (has_clipboard ? "" : "   (no clipboard here)");
        } else if (key == KeyCode::eV) {
            const std::string text = mgr_->getClipboardText();
            window_->setTitle("Clipboard: " + text);
            VNE_LOG_INFO << "clipboard holds \"" << text << "\"" << (has_clipboard ? "" : "   (no clipboard here)");
        } else if (key == KeyCode::eI) {
            setNextIcon();
        }
    }

    void onShutdown() override {
        window_ = nullptr;
        mgr_ = nullptr;
    }

   private:
    void setNextIcon() {
        const IconColor& color = kIconColors[icon_ % kIconColors.size()];
        ++icon_;
        window_->setWindowIcon(makeDisc(color), kIconSize, kIconSize);

        std::string result = std::string("Icon: ") + color.name;
        if (!mgr_->getCapabilities().icon) {
            result += " (this window system has no window icons)";
        } else if (desktopIgnoresIcons()) {
            result += " (GNOME does not show window icons)";
        }
        window_->setTitle(result);
        VNE_LOG_INFO << result;
    }

    vne::xwin::Window* window_ = nullptr;
    vne::xwin::WindowManager* mgr_ = nullptr;
    std::size_t icon_ = 0U;
    std::uint32_t copies_ = 0U;
};

std::unique_ptr<vne::xwin::examples::ExampleBase> createExample() {
    return std::make_unique<ClipboardIconExample>();
}
