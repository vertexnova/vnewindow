#pragma once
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

#include "common/native_window.h"

#include <X11/Xlib.h>

#include <cstdint>
#include <span>
#include <string>

namespace vne::xwin {

class WindowController;
class X11Platform;

/** @brief One Xlib window, managed through ICCCM and EWMH requests to the window manager. */
class X11NativeWindow final : public INativeWindow {
   public:
    X11NativeWindow(WindowController& controller, X11Platform& platform) noexcept;
    ~X11NativeWindow() override;

    [[nodiscard]] bool create(const WindowDescriptor& descriptor, std::string& error) override;
    void destroy() override;
    void show() override;
    void hide() override;

    void setTitle(const std::string& utf8_title) override;
    void setMode(WindowMode mode, uint32_t monitor) override;
    void setPosition(int32_t x, int32_t y) override;
    void setSize(uint32_t width, uint32_t height) override;
    void setLimits(const WindowLimits& limits) override;
    void setResizable(bool enabled) override;
    void setAlwaysOnTop(bool enabled) override;
    void setCursor(WindowCursor cursor) override;
    void setIcon(std::span<const uint8_t> rgba, uint32_t width, uint32_t height) override;
    void minimize() override;
    void restore() override;

    [[nodiscard]] NativeWindowHandle nativeHandle() const override;

    // Used by X11Platform
    void handleEvent(XEvent& event);
    void scaleChanged();
    /** Answers the window manager's pending _NET_WM_SYNC_REQUEST, once the new size was drawn. */
    void acknowledgeResize();
    void activate();
    /** Moves a held pointer back to the middle of the window, so that it never reaches an edge. */
    void centerPointer();

   private:
    void handleKey(XKeyEvent& event, bool pressed);
    void handleButton(const XButtonEvent& event, bool pressed);
    void handleFocus(const XFocusChangeEvent& event, bool focused);
    void readState();
    void readPosition();
    void changeState(bool add, Atom first, Atom second = 0);
    void updateSizeHints(uint32_t width, uint32_t height);
    void updateSizeHints();
    void createSyncCounter();
    void setDecorated(bool decorated);
    void handleMotion(const XMotionEvent& event);
    /** Holds the pointer for WindowCursor::eDisabled while the window has the keyboard. */
    void updatePointerLock(bool focused);
    bool grabPointer();

    WindowController& controller_;
    X11Platform& platform_;
    ::Window window_ = 0;
    Colormap colormap_ = 0;
    Cursor blank_cursor_ = 0;
    /** _NET_WM_SYNC_REQUEST: the counter, the value asked for, and whether its size has arrived. */
    XID sync_counter_ = 0;
    uint32_t sync_value_low_ = 0;
    int32_t sync_value_high_ = 0;
    bool is_sync_requested_ = false;
    bool has_sync_size_ = false;
    /** Event polls the answer has waited for a frame of the new size; see acknowledgeResize(). */
    static constexpr uint32_t kMaxSyncAckDeferredPolls = 30U;
    uint32_t sync_ack_deferred_polls_ = 0;
    bool is_mapped_ = false;
    bool should_focus_on_show_ = true;
    bool has_position_ = false;
    bool is_pointer_disabled_ = false;
    bool is_pointer_locked_ = false;
    bool is_pointer_grabbed_ = false;
    XPoint saved_pointer_{};         ///< Where the pointer goes back to when it is let go
    XPoint last_pointer_{};          ///< Position of the last motion event while the pointer is held
    XPoint center_pointer_{};        ///< Where centerPointer() put it; the motion event of that is not movement
    bool is_warp_pending_ = false;   ///< That motion event has not arrived yet
    unsigned long warp_serial_ = 0;  ///< Request number of the move; events from before it have a lower one
    /** Requested modes; the window manager's answer arrives as a property change. */
    bool is_fullscreen_ = false;
    bool is_maximized_ = false;
    WindowMode cover_mode_ = WindowMode::eFullscreen;
    bool is_observed_fullscreen_ = false;
    bool is_observed_maximized_ = false;
    /** Geometry to return to after covering another monitor. */
    bool has_changed_monitor_ = false;
    WindowPosition windowed_position_{};
};

}  // namespace vne::xwin
