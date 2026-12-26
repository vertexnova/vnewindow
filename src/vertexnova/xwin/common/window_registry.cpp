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

#include "common/window_registry.h"

#include "common/last_error.h"
#include "common/window_controller.h"

#include <vertexnova/logging/logging.h>

#include <algorithm>
#include <cassert>
#include <utility>

namespace vne::xwin {
namespace {
CREATE_VNE_LOGGER_CATEGORY("vne.xwin");
}  // namespace

WindowRegistry::WindowRegistry(std::unique_ptr<INativePlatform> platform)
    : platform_(std::move(platform)) {}

WindowRegistry::~WindowRegistry() {
    dispatch_depth_ = 0;
    teardown();
}

// -------------------------------------------------------------------------------------------------
// Lifetime
// -------------------------------------------------------------------------------------------------

bool WindowRegistry::connect(std::string& error) {
    is_connected_ = platform_->connect(error);
    return is_connected_;
}

void WindowRegistry::shutdown() {
    checkThread("WindowManager::shutdown");
    if (!isConnected()) {
        return;
    }
    if (dispatch_depth_ > 0) {
        // Called from inside a callback: close the windows now, disconnect once the pump returns.
        destroyAllWindows();
        is_shutdown_requested_ = true;
        return;
    }
    teardown();
}

void WindowRegistry::teardown() {
    if (!is_connected_) {
        return;
    }
    destroyAllWindows();
    destroyDeferred();
    platform_->disconnect();
    is_connected_ = false;
    is_shutdown_requested_ = false;
}

// -------------------------------------------------------------------------------------------------
// Windows
// -------------------------------------------------------------------------------------------------

std::shared_ptr<Window> WindowRegistry::openWindow(const WindowDescriptor& descriptor) {
    checkThread("WindowManager::openWindow");
    setLastError({});
    if (!isConnected()) {
        setLastError("The WindowManager was shut down.");
        return nullptr;
    }
    const WindowCapabilities capabilities = platform_->capabilities();
    if (!capabilities.multiple_windows && !windows_.empty()) {
        setLastError("This window system supports only one window.");
        return nullptr;
    }

    auto controller = std::make_unique<WindowController>(*this, platform_->api(), capabilities, descriptor);
    const std::shared_ptr<Window> window(new Window(std::move(controller)));
    WindowController& created = WindowController::from(*window);

    std::string error;
    if (!created.create(platform_->createWindow(created), error)) {
        setLastError(error.empty() ? std::string("The window system could not create the window.") : error);
        VNE_LOG_ERROR << "vne::xwin: openWindow failed: " << error;
        created.detach();
        return nullptr;
    }
    windows_.push_back(window);
    if (!primary_) {
        primary_ = window;
    }
    return window;
}

bool WindowRegistry::owns(const std::shared_ptr<Window>& window) const noexcept {
    return window && std::find(windows_.begin(), windows_.end(), window) != windows_.end();
}

void WindowRegistry::removeWindow(const std::shared_ptr<Window>& window) {
    checkThread("WindowManager::removeWindow");
    if (!owns(window)) {
        return;
    }
    std::shared_ptr<Window> removed = window;  // `window` may refer into windows_
    windows_.erase(std::find(windows_.begin(), windows_.end(), removed));
    if (primary_ == removed) {
        primary_ = windows_.empty() ? nullptr : windows_.front();
    }
    deferDestroy(std::move(removed));
}

void WindowRegistry::destroyAllWindows() {
    while (!windows_.empty()) {
        std::shared_ptr<Window> window = std::move(windows_.front());
        windows_.erase(windows_.begin());
        deferDestroy(std::move(window));
    }
    primary_.reset();
}

void WindowRegistry::deferDestroy(std::shared_ptr<Window> window) {
    WindowController& controller = WindowController::from(*window);
    controller.close();
    if (dispatch_depth_ > 0) {
        deferred_.push_back(std::move(window));
    } else {
        controller.detach();
    }
}

void WindowRegistry::destroyDeferred() {
    for (const auto& window : deferred_) {
        WindowController::from(*window).detach();
    }
    deferred_.clear();
}

void WindowRegistry::setPrimaryWindow(const std::shared_ptr<Window>& window) {
    if (owns(window)) {
        primary_ = window;
    }
}

std::shared_ptr<Window> WindowRegistry::focusedWindow() const noexcept {
    for (const auto& window : windows_) {
        if (&WindowController::from(*window) == focused_) {
            return window;
        }
    }
    return nullptr;
}

void WindowRegistry::focusWindow(const std::shared_ptr<Window>& window) {
    checkThread("WindowManager::focusWindow");
    if (!isConnected() || !owns(window) || !window->isOpen()) {
        return;
    }
    if (INativeWindow* native = WindowController::from(*window).native()) {
        platform_->focusWindow(*native);
    }
}

void WindowRegistry::onWindowFocusChanged(const WindowController& window, bool focused) noexcept {
    if (focused) {
        focused_ = &window;
    } else if (focused_ == &window) {
        focused_ = nullptr;
    }
}

// -------------------------------------------------------------------------------------------------
// Events
// -------------------------------------------------------------------------------------------------

void WindowRegistry::pumpEvents() {
    checkThread("WindowManager::processEvents");
    if (dispatch_depth_ > 0 || !is_connected_) {
        return;  // no re-entry from a callback
    }
    destroyDeferred();
    if (!is_shutdown_requested_) {
        const DispatchScope scope(dispatch_depth_);
        platform_->pumpEvents();
    }
    destroyDeferred();
    if (is_shutdown_requested_) {
        teardown();
    }
}

void WindowRegistry::invokeCallback(const std::function<void()>& callback) {
    const DispatchScope scope(dispatch_depth_);
    callback();
}

// -------------------------------------------------------------------------------------------------
// System
// -------------------------------------------------------------------------------------------------

std::vector<MonitorInfo> WindowRegistry::monitors() const {
    checkThread("WindowManager::getMonitors");
    return isConnected() ? platform_->monitors() : std::vector<MonitorInfo>{};
}

std::string WindowRegistry::clipboardText() {
    checkThread("WindowManager::getClipboardText");
    return isConnected() ? platform_->clipboardText() : std::string{};
}

void WindowRegistry::setClipboardText(const std::string& utf8_text) {
    checkThread("WindowManager::setClipboardText");
    if (isConnected()) {
        platform_->setClipboardText(utf8_text);
    }
}

void WindowRegistry::checkThread(const char* function) const {
#ifndef NDEBUG
    if (std::this_thread::get_id() != owner_thread_) {
        VNE_LOG_ERROR << "vne::xwin: " << function << " must be called on the thread that created the WindowManager.";
        assert(false && "vne::xwin called from the wrong thread");
    }
#else
    (void)function;
#endif
}

}  // namespace vne::xwin
