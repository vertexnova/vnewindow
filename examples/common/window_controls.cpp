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

#include "common/window_controls.h"

#include "common/describe.h"
#include "common/example_log.h"

#include "vertexnova/events/events.h"
#include "vertexnova/xwin/xwin_types.h"

#include <cstdint>
#include <string>

namespace vne::xwin::examples {

namespace {

constexpr int kMoveStep = 40;
constexpr int kResizeStep = 80;
constexpr float kHiddenSeconds = 2.0F;
constexpr WindowSize kLimitMinSize{400U, 300U};
constexpr WindowSize kLimitMaxSize{1600U, 900U};

const char* onOff(bool is_on) noexcept {
    return is_on ? "on" : "off";
}

/** Logs the call, and says so when the backend cannot carry it out. */
void command(std::string_view call, bool is_supported) {
    VNE_LOG_INFO << "-> " << call << (is_supported ? "" : "   (not supported by this backend)");
}

}  // namespace

void WindowControls::attach(Window& window, const WindowCapabilities& capabilities) {
    window_ = &window;
    capabilities_ = capabilities;
}

void WindowControls::logHelp() {
    VNE_LOG_INFO << "Keys: [F] fullscreen  [B] borderless  [W] windowed  [M] maximize";
    VNE_LOG_INFO << "      [N] minimize    [R] restore     [H] hide for 2 seconds";
    VNE_LOG_INFO << "      [A] on top      [Z] resizable   [C] cursor    [T] title";
    VNE_LOG_INFO << "      [L] size limits [arrows] move   [+/-] resize";
    VNE_LOG_INFO << "      [S] print state [ESC] quit";
}

void WindowControls::logState(std::string_view when) const {
    if (window_ == nullptr) {
        return;
    }
    const WindowPosition position = window_->getPosition();
    VNE_LOG_INFO << "state (" << when << "): mode=" << describe(window_->getWindowMode())
                 << " size=" << describe(window_->getSize()) << " fb=" << describe(window_->getFramebufferSize())
                 << " pos=(" << position.x << ", " << position.y << ") dpi=" << window_->getDpiScale()
                 << " focused=" << onOff(window_->isFocused()) << " on_top=" << onOff(window_->isAlwaysOnTop())
                 << " resizable=" << onOff(window_->isResizable()) << " cursor=" << describe(window_->getCursor());
}

void WindowControls::update(float dt_seconds) {
    // A hidden window gets no keys, so it comes back by itself.
    if (window_ == nullptr || hidden_seconds_ <= 0.0F) {
        return;
    }
    hidden_seconds_ -= dt_seconds;
    if (hidden_seconds_ <= 0.0F) {
        VNE_LOG_INFO << "-> show()";
        window_->show();
    }
}

void WindowControls::onEvent(const vne::events::Event& event) {
    using vne::events::KeyCode;
    if (window_ == nullptr || event.type() != vne::events::EventType::eKeyPressed
        || event.windowId() != window_->getId()) {
        return;
    }

    switch (static_cast<const vne::events::KeyPressedEvent&>(event).keyCode()) {
        case KeyCode::eF:
            command(std::string("setFullscreen ") + onOff(!window_->isFullscreen()), capabilities_.fullscreen);
            window_->setFullscreen(!window_->isFullscreen());
            break;
        case KeyCode::eB:
            command("setWindowMode borderless", capabilities_.fullscreen);
            window_->setWindowMode(WindowMode::eBorderless);
            break;
        case KeyCode::eW:
            command("setWindowMode windowed", true);
            window_->setWindowMode(WindowMode::eWindowed);
            break;
        case KeyCode::eM:
            command("maximize", capabilities_.maximize);
            window_->maximize();
            break;
        case KeyCode::eN:
            command("minimize", capabilities_.minimize);
            window_->minimize();
            break;
        case KeyCode::eR:
            command("restore", true);
            window_->restore();
            break;
        case KeyCode::eH:
            command("hide", capabilities_.hide);
            window_->hide();
            hidden_seconds_ = capabilities_.hide ? kHiddenSeconds : 0.0F;
            break;
        case KeyCode::eA:
            command(std::string("setAlwaysOnTop ") + onOff(!window_->isAlwaysOnTop()), capabilities_.always_on_top);
            window_->setAlwaysOnTop(!window_->isAlwaysOnTop());
            break;
        case KeyCode::eZ:
            command(std::string("setResizable ") + onOff(!window_->isResizable()), capabilities_.resizable);
            window_->setResizable(!window_->isResizable());
            break;
        case KeyCode::eC:
            cycleCursor();
            break;
        case KeyCode::eT: {
            const std::string title = "vnewindow title " + std::to_string(++title_count_);
            command("setTitle \"" + title + "\"", true);
            window_->setTitle(title);
            break;
        }
        case KeyCode::eL:
            toggleLimits();
            break;
        case KeyCode::eS:
            logState("on demand");
            break;
        case KeyCode::eLeft:
            nudge(-kMoveStep, 0);
            break;
        case KeyCode::eRight:
            nudge(kMoveStep, 0);
            break;
        case KeyCode::eUp:
            nudge(0, -kMoveStep);
            break;
        case KeyCode::eDown:
            nudge(0, kMoveStep);
            break;
        case KeyCode::eEqual:
            resizeBy(kResizeStep);
            break;
        case KeyCode::eMinus:
            resizeBy(-kResizeStep);
            break;
        default:
            break;
    }
}

void WindowControls::cycleCursor() {
    const WindowCursor current = window_->getCursor();
    const WindowCursor next = current == WindowCursor::eNormal   ? WindowCursor::eHidden
                              : current == WindowCursor::eHidden ? WindowCursor::eDisabled
                                                                 : WindowCursor::eNormal;
    command(std::string("setCursor ") + describe(next), capabilities_.cursor);
    window_->setCursor(next);
}

void WindowControls::toggleLimits() {
    has_limits_ = !has_limits_;
    WindowLimits limits{};
    if (has_limits_) {
        limits.min_size = kLimitMinSize;
        limits.max_size = kLimitMaxSize;
        limits.has_min_size = true;
        limits.has_max_size = true;
    }
    command("setWindowLimits " + (has_limits_ ? describe(kLimitMinSize) + " to " + describe(kLimitMaxSize) : "cleared"),
            capabilities_.resizable);
    window_->setWindowLimits(limits);
}

void WindowControls::nudge(int dx, int dy) {
    WindowPosition position = window_->getPosition();
    position.x += dx;
    position.y += dy;
    command("setPosition " + std::to_string(position.x) + ", " + std::to_string(position.y), capabilities_.position);
    window_->setPosition(position.x, position.y);
}

void WindowControls::resizeBy(int delta) {
    const int width = static_cast<int>(window_->getWidth()) + delta;
    const int height = static_cast<int>(window_->getHeight()) + delta;
    if (width <= 0 || height <= 0) {
        return;
    }
    command("resize " + std::to_string(width) + ", " + std::to_string(height), capabilities_.resize);
    window_->resize(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height));
}

}  // namespace vne::xwin::examples
