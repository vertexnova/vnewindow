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
 * Controls: C - copy a line of text, V - paste (log what the clipboard holds), I - next icon,
 * ESC - quit. Copy here and paste in another application, and the other way round.
 *
 * The first icon is the VertexNova medallion. GNOME does not show icons that windows set: its dock
 * takes them from an installed .desktop file, which install_desktop_entry.sh writes.
 */

#include "common/describe.h"
#include "common/example_base.h"
#include "logo.h"

#include "vertexnova/xwin/window_manager.h"

#include <vertexnova/events/events.h>
#include <vertexnova/logging/logging.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kIconSize = 64U;

/** A disc in one of a few colors on a transparent background, as RGBA8 rows. */
std::vector<uint8_t> makeDisc(std::size_t number, uint32_t side) {
    constexpr std::array<std::array<uint8_t, 3>, 2> kColors = {{{64, 178, 90}, {64, 128, 230}}};
    const auto& color = kColors[number % kColors.size()];

    std::vector<uint8_t> pixels(static_cast<std::size_t>(side) * side * 4U, 0);
    const int center = static_cast<int>(side) / 2;
    for (int y = 0; y < static_cast<int>(side); ++y) {
        for (int x = 0; x < static_cast<int>(side); ++x) {
            if ((x - center) * (x - center) + (y - center) * (y - center) > (center - 2) * (center - 2)) {
                continue;
            }
            const std::size_t at = (static_cast<std::size_t>(y) * side + static_cast<std::size_t>(x)) * 4U;
            pixels[at] = color[0];
            pixels[at + 1U] = color[1];
            pixels[at + 2U] = color[2];
            pixels[at + 3U] = 255;
        }
    }
    return pixels;
}

/** Number 0 is the medallion, the others are discs. */
std::vector<uint8_t> makeImage(std::size_t number, uint32_t side) {
    return number == 0U ? vne::xwin::examples::makeLogo(side) : makeDisc(number - 1U, side);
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
        nextIcon();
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
            nextIcon();
        }
    }

    void onShutdown() override {
        window_ = nullptr;
        mgr_ = nullptr;
    }

   private:
    void nextIcon() {
        const std::size_t number = icon_ % 3U;
        window_->setWindowIcon(makeImage(number, kIconSize), kIconSize, kIconSize);
        VNE_LOG_INFO << "icon " << number + 1U << (mgr_->getCapabilities().icon ? "" : "   (no window icons here)");
        ++icon_;
    }

    vne::xwin::Window* window_ = nullptr;
    vne::xwin::WindowManager* mgr_ = nullptr;
    std::size_t icon_ = 0U;
    std::uint32_t copies_ = 0U;
};

std::unique_ptr<vne::xwin::examples::ExampleBase> createExample() {
    return std::make_unique<ClipboardIconExample>();
}
