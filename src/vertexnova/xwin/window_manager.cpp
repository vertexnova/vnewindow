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

#include "vertexnova/xwin/window_manager.h"

#include "common/window_registry.h"
#include "event_emitter.h"

namespace vne::xwin {

WindowManager::WindowManager(std::unique_ptr<WindowRegistry> registry) noexcept
    : registry_(std::move(registry)) {}

WindowManager::~WindowManager() = default;

void WindowManager::shutdown() {
    registry_->shutdown();
}
bool WindowManager::isInitialized() const noexcept {
    return registry_->isConnected();
}

std::shared_ptr<Window> WindowManager::openWindow(const WindowDescriptor& descriptor) {
    return registry_->openWindow(descriptor);
}
std::shared_ptr<Window> WindowManager::openWindow(const std::string& title, uint32_t width, uint32_t height) {
    return registry_->openWindow(WindowDescriptor(title, width, height));
}
void WindowManager::removeWindow(const std::shared_ptr<Window>& window) {
    registry_->removeWindow(window);
}
void WindowManager::destroyAllWindows() {
    registry_->destroyAllWindows();
}

std::size_t WindowManager::getWindowCount() const noexcept {
    return registry_->windows().size();
}
std::vector<std::shared_ptr<Window>> WindowManager::getWindows() const {
    return registry_->windows();
}
std::shared_ptr<Window> WindowManager::getPrimaryWindow() const noexcept {
    return registry_->primaryWindow();
}
void WindowManager::setPrimaryWindow(const std::shared_ptr<Window>& window) {
    registry_->setPrimaryWindow(window);
}
std::shared_ptr<Window> WindowManager::getFocusedWindow() const noexcept {
    return registry_->focusedWindow();
}
void WindowManager::focusWindow(const std::shared_ptr<Window>& window) {
    registry_->focusWindow(window);
}
std::shared_ptr<Window> WindowManager::findWindow(vne::events::WindowId id) const {
    for (const auto& window : registry_->windows()) {
        if (window->getId() == id) {
            return window;
        }
    }
    return nullptr;
}

void WindowManager::processEvents() {
    registry_->pumpEvents();
}
bool WindowManager::shouldClose() const noexcept {
    for (const auto& window : registry_->windows()) {
        if (!window->isOpen()) {
            return true;
        }
    }
    return false;
}
bool WindowManager::shouldCloseAll() const noexcept {
    for (const auto& window : registry_->windows()) {
        if (window->isOpen()) {
            return false;
        }
    }
    return !registry_->windows().empty();
}
void WindowManager::notifyApplicationLifecycle(ApplicationLifecycle transition) {
    EventEmitter::applicationLifecycle(transition);
}

WindowAPI WindowManager::getWindowAPI() const noexcept {
    return registry_->platform().api();
}
std::string WindowManager::getPlatformInfo() const {
    return registry_->platform().info();
}
WindowCapabilities WindowManager::getCapabilities() const {
    return registry_->platform().capabilities();
}
std::vector<MonitorInfo> WindowManager::getMonitors() const {
    return registry_->monitors();
}
std::string WindowManager::getClipboardText() const {
    return registry_->clipboardText();
}
void WindowManager::setClipboardText(const std::string& utf8_text) {
    registry_->setClipboardText(utf8_text);
}

}  // namespace vne::xwin
