#pragma once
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

/** @file window_controller.h Everything about a window that does not depend on the operating system. */

#include "vertexnova/xwin/monitor_info.h"
#include "vertexnova/xwin/native_window_handle.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_capabilities.h"
#include "vertexnova/xwin/window_descriptor.h"
#include "vertexnova/xwin/xwin_types.h"

#include "common/native_window.h"
#include "event_emitter.h"

#include <vertexnova/events/types.h>

#include <array>
#include <atomic>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <span>
#include <string>

namespace vne::xwin {

class WindowRegistry;

/**
 * @brief State, rules and events of one window, shared by every backend.
 *
 * Backends report facts through the notify and input functions; this class drops duplicates, keeps
 * the getters current and emits one vne::events event per real change. Commands from Window arrive
 * here and reach the INativeWindow only while the window is open and the platform supports them.
 */
class WindowController final {
   public:
    WindowController(WindowRegistry& registry,
                     WindowAPI api,
                     const WindowCapabilities& capabilities,
                     const WindowDescriptor& descriptor);
    ~WindowController();

    WindowController(const WindowController&) = delete;
    WindowController& operator=(const WindowController&) = delete;
    WindowController(WindowController&&) = delete;
    WindowController& operator=(WindowController&&) = delete;

    /** @brief The controller behind a public Window. */
    [[nodiscard]] static WindowController& from(Window& window) noexcept { return *window.controller_; }

    // =============================================================================================
    // Called by WindowRegistry
    // =============================================================================================

    [[nodiscard]] bool create(std::unique_ptr<INativeWindow> native, std::string& error);
    /** @brief Closes and drops the native window and the registry; only getters work afterwards. */
    void detach();
    [[nodiscard]] INativeWindow* native() const noexcept { return native_.get(); }

    // =============================================================================================
    // Commands, forwarded from Window
    // =============================================================================================

    void close();
    void resize(uint32_t width, uint32_t height);
    void setWindowLimits(const WindowLimits& limits);
    void setPosition(int32_t x, int32_t y);
    void setWindowMode(WindowMode mode, uint32_t monitor);
    void setFullscreen(bool enabled);
    void minimize();
    void restore();
    void show();
    void hide();
    void setTitle(const std::string& title);
    void setResizable(bool enabled);
    void setAlwaysOnTop(bool enabled);
    void setCursor(WindowCursor cursor);
    void setIcon(std::span<const uint8_t> rgba_pixels, uint32_t width, uint32_t height);

    // =============================================================================================
    // Getters (the first group may be called from a render thread)
    // =============================================================================================

    [[nodiscard]] vne::events::WindowId id() const noexcept { return id_; }
    [[nodiscard]] WindowAPI api() const noexcept { return api_; }
    [[nodiscard]] bool isOpen() const noexcept { return is_open_.load(std::memory_order_acquire); }
    [[nodiscard]] WindowSize size() const noexcept { return unpack(size_.load(std::memory_order_acquire)); }
    [[nodiscard]] WindowSize framebufferSize() const noexcept {
        return unpack(framebuffer_size_.load(std::memory_order_acquire));
    }
    [[nodiscard]] float scale() const noexcept { return scale_.load(std::memory_order_acquire); }
    [[nodiscard]] NativeWindowHandle nativeHandle() const noexcept;

    [[nodiscard]] WindowPosition position() const noexcept { return position_; }
    [[nodiscard]] WindowMode mode() const noexcept { return mode_; }
    [[nodiscard]] const WindowLimits& limits() const noexcept { return limits_; }
    [[nodiscard]] const std::string& title() const noexcept { return title_; }
    [[nodiscard]] WindowCursor cursor() const noexcept { return cursor_; }
    [[nodiscard]] bool isMinimized() const noexcept { return is_minimized_; }
    [[nodiscard]] bool isVisible() const noexcept { return is_visible_; }
    [[nodiscard]] bool isFocused() const noexcept { return is_focused_; }
    [[nodiscard]] bool isResizable() const noexcept { return is_resizable_; }
    [[nodiscard]] bool isAlwaysOnTop() const noexcept { return is_always_on_top_; }
    [[nodiscard]] bool isTransparent() const noexcept { return is_transparent_; }

    // =============================================================================================
    // Reports from the backend: window state
    // =============================================================================================

    /** @brief New drawable size in window units and in pixels. */
    void notifyResize(WindowSize size, WindowSize framebuffer_size);
    void notifyMove(WindowPosition position);
    void notifyScale(float scale);
    void notifyFocus(bool focused);
    void notifyMinimized(bool minimized);
    void notifyMode(WindowMode mode);
    void notifySafeArea(float top, float left, float bottom, float right);
    /** @brief The user asked to close: queue the event and hide, keeping the native window. */
    void requestClose();
    /** @brief The window system destroyed the native window itself. */
    void notifyDestroyed();
    /** @brief Runs WindowDescriptor::on_live_resize, from inside an OS resize loop. */
    void liveResizeTick();

    /** @brief From Window::notifyFramePresented(); any thread. */
    void notifyFramePresented(WindowSize framebuffer_size) noexcept {
        presented_size_.store(pack(framebuffer_size), std::memory_order_release);
        tracks_presents_.store(true, std::memory_order_release);
    }
    /**
     * @brief Whether a frame of the current framebuffer size has been presented.
     * @return true also when the renderer does not report presents.
     */
    [[nodiscard]] bool hasPresentedCurrentSize() const noexcept {
        return !tracks_presents_.load(std::memory_order_acquire)
               || presented_size_.load(std::memory_order_acquire) == framebuffer_size_.load(std::memory_order_acquire);
    }

    // =============================================================================================
    // Reports from the backend: input
    // =============================================================================================

    [[nodiscard]] vne::events::KeyCode mapKey(uint64_t native_key) const;
    [[nodiscard]] vne::events::MouseButton mapButton(uint64_t native_button) const;
    [[nodiscard]] uint8_t mapModifiers(uint64_t native_modifiers) const;

    /** @brief A press of a key that is already down is reported as a repeat. */
    void dispatchKey(vne::events::KeyCode key_code, bool pressed, uint8_t modifiers);
    /** @brief Typed UTF-8 text; control characters are dropped. */
    void dispatchText(const char* utf8_text);
    void dispatchMouseButton(vne::events::MouseButton button, bool pressed, double x, double y, uint8_t modifiers);
    void dispatchMouseMove(double x, double y, uint8_t modifiers);
    /**
     * @brief The backend holds the pointer still for WindowCursor::eDisabled, or lets it go.
     *
     * While it is held, dispatchMouseMove() is ignored, and buttons and scrolling are reported at the
     * position that dispatchMouseDelta() has counted.
     */
    void notifyPointerLock(bool locked) noexcept { is_pointer_locked_ = locked && isOpen(); }
    /** @brief Movement of a held pointer. It adds to the position without limits; ignored when not held. */
    void dispatchMouseDelta(double delta_x, double delta_y, uint8_t modifiers);
    /** @brief In wheel notches: positive y is wheel up, positive x is wheel left (as GLFW and Dear ImGui). */
    void dispatchScroll(float x_offset, float y_offset, double x, double y, uint8_t modifiers);
    void dispatchTouch(uint32_t touch_id, double x, double y, TouchPhase phase, uint8_t modifiers);

   private:
    static constexpr std::size_t kMouseButtonCount = 8U;
    static constexpr unsigned int kSizeShift = 32U;

    /** A size is published as one word, so that a render thread never sees half of a change. */
    [[nodiscard]] static uint64_t pack(WindowSize size) noexcept {
        return (static_cast<uint64_t>(size.width) << kSizeShift) | size.height;
    }
    [[nodiscard]] static WindowSize unpack(uint64_t packed) noexcept {
        return {static_cast<uint32_t>(packed >> kSizeShift), static_cast<uint32_t>(packed)};
    }

    /** @brief True while commands may reach the native window. Also checks the calling thread. */
    [[nodiscard]] bool canExecute(const char* command) const;
    void releaseHeldInput();
    void restoreCursor();
    void markDestroyed();

    WindowRegistry* registry_;
    const vne::events::WindowId id_;
    const WindowAPI api_;
    const WindowCapabilities capabilities_;
    WindowDescriptor descriptor_;

    std::atomic<bool> is_open_{false};
    std::atomic<uint64_t> size_{0U};
    std::atomic<uint64_t> framebuffer_size_{0U};
    std::atomic<uint64_t> presented_size_{0U};
    std::atomic<bool> tracks_presents_{false};
    std::atomic<float> scale_{1.0F};
    mutable std::mutex handle_mutex_;
    NativeWindowHandle handle_{};

    std::string title_;
    WindowPosition position_{};
    WindowMode mode_ = WindowMode::eWindowed;
    WindowLimits limits_{};
    WindowCursor cursor_ = WindowCursor::eNormal;
    bool is_creating_ = false;
    bool is_destroyed_ = false;
    bool is_minimized_ = false;
    bool is_focused_ = false;
    bool is_visible_ = false;
    bool is_resizable_ = false;
    bool is_always_on_top_ = false;
    bool is_transparent_ = false;
    std::array<float, 4> safe_area_{};  ///< top, left, bottom, right

    std::bitset<vne::events::kNumKeyStates> held_keys_;
    std::bitset<kMouseButtonCount> held_buttons_;
    double mouse_x_ = 0.0;
    double mouse_y_ = 0.0;
    bool is_pointer_locked_ = false;

    EventEmitter events_;
    // Declared last so it is destroyed first: destroying it may still report to this object.
    std::unique_ptr<INativeWindow> native_;
};

}  // namespace vne::xwin
