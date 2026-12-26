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

#include "platform/null/null_window.h"

#include "common/window_controller.h"
#include "platform/null/null_platform.h"

namespace vne::xwin {

NullNativeWindow::NullNativeWindow(WindowController& controller, NullPlatform& platform) noexcept
    : controller_(controller)
    , platform_(platform) {}

NullNativeWindow::~NullNativeWindow() {
    destroy();
}

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

bool NullNativeWindow::create(const WindowDescriptor& descriptor, std::string& error) {
    (void)error;
    controller_.notifyScale(1.0F);
    controller_.notifyResize(descriptor.size, descriptor.size);
    controller_.notifyMove(descriptor.position);
    return true;
}

void NullNativeWindow::destroy() {
    platform_.forget(*this);
}

void NullNativeWindow::show() {}

void NullNativeWindow::hide() {}

// -------------------------------------------------------------------------------------------------
// Setters
// -------------------------------------------------------------------------------------------------

void NullNativeWindow::setTitle(const std::string& utf8_title) {
    (void)utf8_title;
}

void NullNativeWindow::setMode(WindowMode mode, uint32_t monitor) {
    (void)monitor;
    controller_.notifyMode(mode);
}

void NullNativeWindow::setPosition(int32_t x, int32_t y) {
    controller_.notifyMove({x, y});
}

void NullNativeWindow::setSize(uint32_t width, uint32_t height) {
    controller_.notifyResize({width, height}, {width, height});
}

void NullNativeWindow::setLimits(const WindowLimits& limits) {
    (void)limits;
}

void NullNativeWindow::setResizable(bool enabled) {
    (void)enabled;
}

void NullNativeWindow::setAlwaysOnTop(bool enabled) {
    (void)enabled;
}

void NullNativeWindow::setCursor(WindowCursor cursor) {
    (void)cursor;
}

void NullNativeWindow::setIcon(std::span<const uint8_t> rgba, uint32_t width, uint32_t height) {
    (void)rgba;
    (void)width;
    (void)height;
}

void NullNativeWindow::minimize() {
    controller_.notifyMinimized(true);
}

void NullNativeWindow::restore() {
    controller_.notifyMinimized(false);
}

void NullNativeWindow::setFocused(bool focused) {
    controller_.notifyFocus(focused);
}

// -------------------------------------------------------------------------------------------------
// Getters
// -------------------------------------------------------------------------------------------------

NativeWindowHandle NullNativeWindow::nativeHandle() const {
    return NativeWindowHandle{};
}

}  // namespace vne::xwin
