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

#include "vertexnova/xwin/window.h"

#include "common/window_controller.h"

namespace vne::xwin {

Window::Window(std::unique_ptr<WindowController> controller) noexcept
    : controller_(std::move(controller)) {}

Window::~Window() = default;

vne::events::WindowId Window::getId() const noexcept {
    return controller_->id();
}
WindowAPI Window::getWindowAPI() const noexcept {
    return controller_->api();
}
NativeWindowHandle Window::getNativeHandle() const noexcept {
    return controller_->nativeHandle();
}

bool Window::isOpen() const noexcept {
    return controller_->isOpen();
}
void Window::close() {
    controller_->close();
}

WindowSize Window::getSize() const noexcept {
    return controller_->size();
}
uint32_t Window::getWidth() const noexcept {
    return controller_->size().width;
}
uint32_t Window::getHeight() const noexcept {
    return controller_->size().height;
}
WindowSize Window::getFramebufferSize() const noexcept {
    return controller_->framebufferSize();
}
uint32_t Window::getFramebufferWidth() const noexcept {
    return controller_->framebufferSize().width;
}
uint32_t Window::getFramebufferHeight() const noexcept {
    return controller_->framebufferSize().height;
}
float Window::getDpiScale() const noexcept {
    return controller_->scale();
}
void Window::resize(uint32_t width, uint32_t height) {
    controller_->resize(width, height);
}
void Window::notifyFramePresented(uint32_t width, uint32_t height) noexcept {
    controller_->notifyFramePresented({width, height});
}
void Window::setWindowLimits(const WindowLimits& limits) {
    controller_->setWindowLimits(limits);
}
WindowPosition Window::getPosition() const noexcept {
    return controller_->position();
}
void Window::setPosition(int32_t x, int32_t y) {
    controller_->setPosition(x, y);
}

void Window::setWindowMode(WindowMode mode, uint32_t monitor) {
    controller_->setWindowMode(mode, monitor);
}
WindowMode Window::getWindowMode() const noexcept {
    return controller_->mode();
}
void Window::setFullscreen(bool enabled) {
    controller_->setFullscreen(enabled);
}
bool Window::isFullscreen() const noexcept {
    return controller_->mode() == WindowMode::eFullscreen;
}
void Window::minimize() {
    controller_->minimize();
}
void Window::maximize() {
    controller_->setWindowMode(WindowMode::eMaximized, kCurrentMonitor);
}
void Window::restore() {
    controller_->restore();
}
bool Window::isMinimized() const noexcept {
    return controller_->isMinimized();
}
void Window::show() {
    controller_->show();
}
void Window::hide() {
    controller_->hide();
}
bool Window::isVisible() const noexcept {
    return controller_->isVisible();
}
bool Window::isFocused() const noexcept {
    return controller_->isFocused();
}

void Window::setTitle(const std::string& title) {
    controller_->setTitle(title);
}
const std::string& Window::getTitle() const noexcept {
    return controller_->title();
}
void Window::setResizable(bool enabled) {
    controller_->setResizable(enabled);
}
bool Window::isResizable() const noexcept {
    return controller_->isResizable();
}
void Window::setAlwaysOnTop(bool enabled) {
    controller_->setAlwaysOnTop(enabled);
}
bool Window::isAlwaysOnTop() const noexcept {
    return controller_->isAlwaysOnTop();
}
bool Window::isTransparent() const noexcept {
    return controller_->isTransparent();
}
void Window::setCursor(WindowCursor cursor) {
    controller_->setCursor(cursor);
}
WindowCursor Window::getCursor() const noexcept {
    return controller_->cursor();
}
void Window::setWindowIcon(std::span<const uint8_t> rgba_pixels, uint32_t width, uint32_t height) {
    controller_->setIcon(rgba_pixels, width, height);
}

}  // namespace vne::xwin
