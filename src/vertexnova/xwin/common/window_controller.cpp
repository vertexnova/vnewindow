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

#include "common/window_controller.h"

#include "common/window_registry.h"

#include "vertexnova/xwin/input_mapping.h"

#include <vertexnova/events/events.h>

#include <algorithm>
#include <exception>
#include <limits>
#include <utility>

namespace vne::xwin {
namespace {

constexpr uint32_t kMaxIconSide = 4096U;
constexpr unsigned char kFirstPrintable = 0x20U;
constexpr unsigned char kDelete = 0x7FU;

vne::events::WindowId nextWindowId() noexcept {
    // Starts at 1 so 0 stays vne::events::kInvalidWindowId. Never reused: a window recreated after
    // a platform teardown is a different window, and stale ids must not silently resolve to it.
    static std::atomic<vne::events::WindowId> s_next_window_id{1};
    const vne::events::WindowId id = s_next_window_id.fetch_add(1, std::memory_order_relaxed);
    if (id == std::numeric_limits<vne::events::WindowId>::max() || id == vne::events::kInvalidWindowId) {
        std::terminate();
    }
    return id;
}

WindowDescriptor normalized(WindowDescriptor descriptor) {
    descriptor.size.width = std::max(descriptor.size.width, 1U);
    descriptor.size.height = std::max(descriptor.size.height, 1U);
    return descriptor;
}

}  // namespace

WindowController::WindowController(WindowRegistry& registry,
                                   WindowAPI api,
                                   const WindowCapabilities& capabilities,
                                   const WindowDescriptor& descriptor)
    : registry_(&registry)
    , id_(nextWindowId())
    , api_(api)
    , capabilities_(capabilities)
    , descriptor_(normalized(descriptor))
    , size_(pack(descriptor_.size))
    , framebuffer_size_(pack(descriptor_.size))
    , title_(descriptor_.title)
    , is_visible_(descriptor_.visible || !capabilities_.hide)
    , is_resizable_(capabilities_.resizable)
    , is_transparent_(descriptor_.transparent && capabilities_.transparency)
    , events_(id_, descriptor_) {
    handle_.api = api_;
}

WindowController::~WindowController() {
    close();
}

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

bool WindowController::create(std::unique_ptr<INativeWindow> native, std::string& error) {
    native_ = std::move(native);
    is_creating_ = true;
    is_open_.store(true, std::memory_order_release);
    if (!native_ || !native_->create(descriptor_, error)) {
        is_open_.store(false, std::memory_order_release);
        is_destroyed_ = true;
        is_creating_ = false;
        return false;
    }
    {
        const std::lock_guard<std::mutex> lock(handle_mutex_);
        handle_ = native_->nativeHandle();
    }

    // Everything else is applied through the same paths the application uses later, so a backend
    // implements each setting once. The window is still hidden at this point.
    if (descriptor_.limits.has_min_size || descriptor_.limits.has_max_size) {
        setWindowLimits(descriptor_.limits);
    }
    setResizable(descriptor_.resizable);
    setAlwaysOnTop(descriptor_.always_on_top);
    setCursor(descriptor_.cursor);
    setWindowMode(descriptor_.mode, descriptor_.monitor);
    if (is_visible_ && native_) {
        native_->show();
    }
    is_creating_ = false;

    if (descriptor_.enable_input) {
        const WindowSize current = size();
        vne::events::Input::updateWindowSize(static_cast<int>(current.width), static_cast<int>(current.height));
    }
    return true;
}

void WindowController::close() {
    if (is_destroyed_ || !native_) {
        is_open_.store(false, std::memory_order_release);
        return;
    }
    releaseHeldInput();
    notifyFocus(false);
    restoreCursor();
    markDestroyed();
    native_->destroy();
}

void WindowController::detach() {
    close();
    native_.reset();
    registry_ = nullptr;
}

void WindowController::markDestroyed() {
    is_open_.store(false, std::memory_order_release);
    is_destroyed_ = true;
    is_visible_ = false;
    is_pointer_locked_ = false;
    const std::lock_guard<std::mutex> lock(handle_mutex_);
    handle_ = NativeWindowHandle{};
    handle_.api = api_;
}

NativeWindowHandle WindowController::nativeHandle() const noexcept {
    const std::lock_guard<std::mutex> lock(handle_mutex_);
    return handle_;
}

// -------------------------------------------------------------------------------------------------
// Commands
// -------------------------------------------------------------------------------------------------

bool WindowController::canExecute(const char* command) const {
    if (registry_ != nullptr) {
        registry_->checkThread(command);
    }
    return native_ != nullptr && !is_destroyed_ && isOpen();
}

void WindowController::resize(uint32_t width, uint32_t height) {
    if (canExecute("Window::resize") && capabilities_.resize && width > 0U && height > 0U) {
        native_->setSize(width, height);
    }
}

void WindowController::setWindowLimits(const WindowLimits& limits) {
    if (canExecute("Window::setWindowLimits") && capabilities_.resizable) {
        limits_ = limits;
        native_->setLimits(limits_);
    }
}

void WindowController::setPosition(int32_t x, int32_t y) {
    if (canExecute("Window::setPosition") && capabilities_.position) {
        native_->setPosition(x, y);
    }
}

void WindowController::setWindowMode(WindowMode mode, uint32_t monitor) {
    if (!canExecute("Window::setWindowMode") || (mode == mode_ && monitor == kCurrentMonitor)) {
        return;
    }
    const bool covers_monitor = mode == WindowMode::eFullscreen || mode == WindowMode::eBorderless;
    if ((covers_monitor && !capabilities_.fullscreen) || (mode == WindowMode::eMaximized && !capabilities_.maximize)) {
        return;
    }
    native_->setMode(mode, monitor);
}

void WindowController::setFullscreen(bool enabled) {
    if (enabled) {
        setWindowMode(WindowMode::eFullscreen, kCurrentMonitor);
    } else if (mode_ == WindowMode::eFullscreen) {
        setWindowMode(WindowMode::eWindowed, kCurrentMonitor);
    }
}

void WindowController::minimize() {
    if (canExecute("Window::minimize") && capabilities_.minimize) {
        native_->minimize();
    }
}

void WindowController::restore() {
    if (!canExecute("Window::restore")) {
        return;
    }
    if (is_minimized_) {
        native_->restore();
    } else {
        setWindowMode(WindowMode::eWindowed, kCurrentMonitor);
    }
}

void WindowController::show() {
    if (canExecute("Window::show") && capabilities_.hide && !is_visible_) {
        is_visible_ = true;
        native_->show();
    }
}

void WindowController::hide() {
    if (canExecute("Window::hide") && capabilities_.hide && is_visible_) {
        is_visible_ = false;
        native_->hide();
    }
}

void WindowController::setTitle(const std::string& title) {
    if (canExecute("Window::setTitle")) {
        title_ = title;
        native_->setTitle(title_);
    }
}

void WindowController::setResizable(bool enabled) {
    if (canExecute("Window::setResizable") && capabilities_.resizable && enabled != is_resizable_) {
        is_resizable_ = enabled;
        native_->setResizable(enabled);
    }
}

void WindowController::setAlwaysOnTop(bool enabled) {
    if (canExecute("Window::setAlwaysOnTop") && capabilities_.always_on_top && enabled != is_always_on_top_) {
        is_always_on_top_ = enabled;
        native_->setAlwaysOnTop(enabled);
    }
}

void WindowController::setCursor(WindowCursor cursor) {
    if (canExecute("Window::setCursor") && capabilities_.cursor && cursor != cursor_) {
        cursor_ = cursor;
        native_->setCursor(cursor);
    }
}

void WindowController::restoreCursor() {
    // Hiding or confining the pointer can outlive the window (Win32 ClipCursor, AppKit NSCursor).
    if (native_ && cursor_ != WindowCursor::eNormal) {
        cursor_ = WindowCursor::eNormal;
        native_->setCursor(cursor_);
    }
}

void WindowController::setIcon(std::span<const uint8_t> rgba_pixels, uint32_t width, uint32_t height) {
    if (!canExecute("Window::setWindowIcon") || !capabilities_.icon || width == 0U || height == 0U
        || width > kMaxIconSide || height > kMaxIconSide) {
        return;
    }
    const std::size_t bytes = static_cast<std::size_t>(width) * height * 4U;
    if (rgba_pixels.size() >= bytes) {
        native_->setIcon(rgba_pixels.first(bytes), width, height);
    }
}

// -------------------------------------------------------------------------------------------------
// Reports: window state
// -------------------------------------------------------------------------------------------------

void WindowController::notifyResize(WindowSize size, WindowSize framebuffer_size) {
    if (!isOpen()) {
        return;
    }
    const bool size_changed = size_.exchange(pack(size), std::memory_order_acq_rel) != pack(size);
    const bool framebuffer_changed =
        framebuffer_size_.exchange(pack(framebuffer_size), std::memory_order_acq_rel) != pack(framebuffer_size);
    // A scale change alone resizes the framebuffer; renderers need the event for that too.
    if ((size_changed || framebuffer_changed) && !is_creating_) {
        events_.windowResize(size.width, size.height);
    }
}

void WindowController::notifyMove(WindowPosition position) {
    if (!isOpen() || position == position_) {
        return;
    }
    position_ = position;
    if (!is_creating_) {
        events_.windowMove(position.x, position.y);
    }
}

void WindowController::notifyScale(float scale) {
    if (!isOpen() || scale <= 0.0F || scale == this->scale()) {
        return;
    }
    scale_.store(scale, std::memory_order_release);
    if (!is_creating_) {
        events_.windowDpiChanged(scale);
    }
}

void WindowController::notifyFocus(bool focused) {
    if (focused == is_focused_ || (focused && !isOpen())) {
        return;
    }
    is_focused_ = focused;
    if (registry_ != nullptr) {
        registry_->onWindowFocusChanged(*this, focused);
    }
    if (!focused) {
        // The releases of keys held right now go to whoever has focus next.
        releaseHeldInput();
    }
    events_.windowFocus(focused);
}

void WindowController::notifyMinimized(bool minimized) {
    if (!isOpen() || minimized == is_minimized_) {
        return;
    }
    is_minimized_ = minimized;
    if (minimized) {
        events_.windowMinimize();
    } else {
        events_.windowRestore();
    }
}

void WindowController::notifyMode(WindowMode mode) {
    if (isOpen()) {
        mode_ = mode;
    }
}

void WindowController::notifySafeArea(float top, float left, float bottom, float right) {
    const std::array<float, 4> insets{top, left, bottom, right};
    if (!isOpen() || insets == safe_area_) {
        return;
    }
    safe_area_ = insets;
    events_.windowSafeAreaChanged(top, left, bottom, right);
}

void WindowController::requestClose() {
    if (!isOpen()) {
        return;
    }
    releaseHeldInput();
    restoreCursor();
    is_pointer_locked_ = false;
    is_open_.store(false, std::memory_order_release);
    events_.windowClose();
    if (native_ && !is_destroyed_ && capabilities_.hide) {
        is_visible_ = false;
        native_->hide();
    }
}

void WindowController::notifyDestroyed() {
    if (is_destroyed_) {
        return;
    }
    releaseHeldInput();
    notifyFocus(false);
    const bool was_open = isOpen();
    markDestroyed();
    if (was_open) {
        events_.windowClose();
    }
    if (native_) {
        native_->destroy();
    }
}

void WindowController::liveResizeTick() {
    if (isOpen() && !is_creating_ && registry_ != nullptr && descriptor_.on_live_resize) {
        registry_->invokeCallback(descriptor_.on_live_resize);
    }
}

// -------------------------------------------------------------------------------------------------
// Reports: input
// -------------------------------------------------------------------------------------------------

vne::events::KeyCode WindowController::mapKey(uint64_t native_key) const {
    return mapNativeKeyToEvents(api_, native_key, descriptor_.input_mapping.get());
}

vne::events::MouseButton WindowController::mapButton(uint64_t native_button) const {
    return mapNativeMouseToEvents(api_, native_button, descriptor_.input_mapping.get());
}

uint8_t WindowController::mapModifiers(uint64_t native_modifiers) const {
    return mapNativeModifiersToEvents(api_, native_modifiers, descriptor_.input_mapping.get());
}

void WindowController::dispatchKey(vne::events::KeyCode key_code, bool pressed, uint8_t modifiers) {
    const auto index = static_cast<std::size_t>(static_cast<int>(key_code));
    if (!isOpen() || key_code == vne::events::KeyCode::eUnknown || index >= held_keys_.size()) {
        return;
    }
    if (pressed) {
        const bool repeat = held_keys_.test(index);
        held_keys_.set(index);
        events_.keyDown(key_code, modifiers, repeat);
    } else {
        held_keys_.reset(index);
        events_.keyUp(key_code, modifiers);
    }
}

void WindowController::dispatchText(const char* utf8_text) {
    if (!isOpen() || utf8_text == nullptr) {
        return;
    }
    const auto first = static_cast<unsigned char>(utf8_text[0]);
    if (first < kFirstPrintable || first == kDelete) {
        return;
    }
    events_.textInput(utf8_text);
}

void WindowController::dispatchMouseButton(
    vne::events::MouseButton button, bool pressed, double x, double y, uint8_t modifiers) {
    const auto index = static_cast<std::size_t>(button);
    if (!isOpen() || index >= held_buttons_.size()) {
        return;
    }
    if (!is_pointer_locked_) {
        mouse_x_ = x;
        mouse_y_ = y;
    }
    held_buttons_.set(index, pressed);
    events_.mouseButton(button, pressed, mouse_x_, mouse_y_, modifiers);
}

void WindowController::dispatchMouseMove(double x, double y, uint8_t modifiers) {
    if (!isOpen() || is_pointer_locked_) {
        return;
    }
    mouse_x_ = x;
    mouse_y_ = y;
    events_.mouseMove(x, y, modifiers);
}

void WindowController::dispatchMouseDelta(double delta_x, double delta_y, uint8_t modifiers) {
    if (!isOpen() || !is_pointer_locked_ || (delta_x == 0.0 && delta_y == 0.0)) {
        return;
    }
    mouse_x_ += delta_x;
    mouse_y_ += delta_y;
    events_.mouseMove(mouse_x_, mouse_y_, modifiers);
}

void WindowController::dispatchScroll(float x_offset, float y_offset, double x, double y, uint8_t modifiers) {
    if (!isOpen() || (x_offset == 0.0F && y_offset == 0.0F)) {
        return;
    }
    if (is_pointer_locked_) {
        x = mouse_x_;
        y = mouse_y_;
    }
    events_.mouseScroll(x_offset, y_offset, x, y, modifiers);
}

void WindowController::dispatchTouch(uint32_t touch_id, double x, double y, TouchPhase phase, uint8_t modifiers) {
    if (isOpen()) {
        events_.touch(touch_id, x, y, phase, modifiers);
    }
}

void WindowController::releaseHeldInput() {
    for (std::size_t i = 0; held_keys_.any() && i < held_keys_.size(); ++i) {
        if (held_keys_.test(i)) {
            held_keys_.reset(i);
            events_.keyUp(static_cast<vne::events::KeyCode>(i), 0);
        }
    }
    for (std::size_t i = 0; held_buttons_.any() && i < held_buttons_.size(); ++i) {
        if (held_buttons_.test(i)) {
            held_buttons_.reset(i);
            events_.mouseButton(static_cast<vne::events::MouseButton>(i), false, mouse_x_, mouse_y_, 0);
        }
    }
}

}  // namespace vne::xwin
