/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   April 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

#include "platform/null/null_platform.h"

#include "platform/null/null_window.h"

namespace vne::xwin {

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

bool NullPlatform::connect(std::string& error) {
    (void)error;
    return true;
}

void NullPlatform::disconnect() {
    focused_ = nullptr;
    clipboard_.clear();
}

std::unique_ptr<INativeWindow> NullPlatform::createWindow(WindowController& controller) {
    return std::make_unique<NullNativeWindow>(controller, *this);
}

void NullPlatform::pumpEvents() {}

void NullPlatform::focusWindow(INativeWindow& window) {
    auto* next = static_cast<NullNativeWindow*>(&window);
    if (focused_ != nullptr && focused_ != next) {
        focused_->setFocused(false);
    }
    focused_ = next;
    focused_->setFocused(true);
}

void NullPlatform::forget(const NullNativeWindow& window) noexcept {
    if (focused_ == &window) {
        focused_ = nullptr;
    }
}

// -------------------------------------------------------------------------------------------------
// System
// -------------------------------------------------------------------------------------------------

void NullPlatform::setClipboardText(const std::string& utf8_text) {
    clipboard_ = utf8_text;
}

std::string NullPlatform::clipboardText() {
    return clipboard_;
}

// -------------------------------------------------------------------------------------------------
// Getters
// -------------------------------------------------------------------------------------------------

WindowAPI NullPlatform::api() const noexcept {
    return WindowAPI::eNullWindow;
}

std::string NullPlatform::info() const {
    return "Null (headless)";
}

WindowCapabilities NullPlatform::capabilities() const {
    WindowCapabilities capabilities;
    capabilities.multiple_windows = true;
    capabilities.position = true;
    capabilities.resize = true;
    capabilities.resizable = true;
    capabilities.decorations = true;
    capabilities.hide = true;
    capabilities.minimize = true;
    capabilities.maximize = true;
    capabilities.fullscreen = true;
    capabilities.always_on_top = true;
    capabilities.transparency = true;
    capabilities.cursor = true;
    capabilities.icon = true;
    capabilities.clipboard = true;
    return capabilities;
}

std::vector<MonitorInfo> NullPlatform::monitors() const {
    return {};
}

}  // namespace vne::xwin
