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

/** @file cocoa_window.h One NSWindow. Plain C++, so that the objects are held as bridge pointers. */

#include "common/native_window.h"

#include <array>
#include <cstdint>
#include <string>

namespace vne::xwin {

class WindowController;

class CocoaNativeWindow final : public INativeWindow {
   public:
    explicit CocoaNativeWindow(WindowController& controller) noexcept;
    ~CocoaNativeWindow() override;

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
    void setIcon(std::span<const uint8_t> /*rgba*/, uint32_t /*width*/, uint32_t /*height*/) override {}
    void minimize() override;
    void restore() override;

    [[nodiscard]] NativeWindowHandle nativeHandle() const override;

    // Used by CocoaPlatform and by the AppKit view and window delegate
    void activate();
    [[nodiscard]] WindowController& controller() const noexcept { return controller_; }
    [[nodiscard]] WindowCursor cursor() const noexcept { return cursor_; }
    void reportGeometry();
    void reportPosition();
    void focusChanged(bool focused);
    void fullscreenChanged(bool fullscreen);
    /** @brief AppKit gave up on a transition; the window stays in the mode it was in. */
    void fullscreenFailed();
    /** @brief Reports a move: the position in view coordinates, or the movement while the pointer is held. */
    void pointerMoved(double x, double y, double delta_x, double delta_y, uint8_t modifiers);
    /** @brief Re-points the first responder at our view after AppKit rebuilds or reparents it. */
    void reassertInputRouting();

   private:
    void cover(uint32_t monitor);
    void uncover();
    void applyMode(WindowMode mode, uint32_t monitor);
    void updateCursorAssociation();

    WindowController& controller_;
    void* ns_window_ = nullptr;
    void* ns_view_ = nullptr;
    void* ns_delegate_ = nullptr;
    WindowCursor cursor_ = WindowCursor::eNormal;
    bool should_focus_on_show_ = true;
    bool is_key_ = false;
    bool is_pointer_locked_ = false;
    /** The move event after a warp also counts the jump, which is not movement of the mouse. */
    bool should_skip_delta_ = false;
    bool should_restore_pointer_ = false;
    std::array<double, 2> saved_pointer_{};  ///< In Quartz screen coordinates
    /** Borderless: the frame to go back to is saved. */
    bool is_covering_ = false;
    uint64_t saved_style_ = 0;
    std::array<double, 4> saved_frame_{};
    bool is_fullscreen_ = false;
    bool is_transitioning_ = false;  ///< AppKit ignores toggles while it animates
    /** A mode that waits for the window to be shown, or for fullscreen to finish changing. */
    bool has_pending_mode_ = false;
    WindowMode pending_mode_ = WindowMode::eWindowed;
    uint32_t pending_monitor_ = kCurrentMonitor;
};

}  // namespace vne::xwin
