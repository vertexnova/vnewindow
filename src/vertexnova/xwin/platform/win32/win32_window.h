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

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <string>

namespace vne::xwin {

class Win32Platform;
class WindowController;

/** @brief One HWND. */
class Win32NativeWindow final : public INativeWindow {
   public:
    Win32NativeWindow(WindowController& controller, Win32Platform& platform) noexcept;
    ~Win32NativeWindow() override;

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

    // Used by Win32Platform
    static LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
    void activate();
    /** Moves a held pointer back to the middle of the window, so that it never reaches an edge. */
    void centerPointer();

   private:
    LRESULT handleMessage(UINT message, WPARAM wparam, LPARAM lparam);
    void handleKey(UINT message, WPARAM wparam, LPARAM lparam);
    void handleButton(UINT message, WPARAM wparam, LPARAM lparam);
    void handleWheel(UINT message, WPARAM wparam, LPARAM lparam);
    void handleChar(wchar_t character);
    void handleSize(WPARAM kind);
    void reportGeometry();
    void reportPosition();
    void handleMotion(LPARAM lparam);
    /** Holds the pointer for WindowCursor::eDisabled while the window has the keyboard. */
    void updatePointerLock();
    void updateCursorClip() const;
    [[nodiscard]] uint8_t modifiers() const;
    [[nodiscard]] DWORD style() const noexcept;
    [[nodiscard]] DWORD extendedStyle() const noexcept;
    void setStyle(DWORD style) const noexcept;
    /** @brief The frame that gives a client area of this size on the window's current monitor. */
    [[nodiscard]] SIZE frameSize(uint32_t width, uint32_t height) const noexcept;
    void cover(uint32_t monitor);
    void uncover();

    WindowController& controller_;
    Win32Platform& platform_;
    HWND hwnd_ = nullptr;
    HICON icon_ = nullptr;  ///< WM_SETICON does not copy, so the window owns it while in use
    WindowLimits limits_{};
    WindowCursor cursor_ = WindowCursor::eNormal;
    bool is_pointer_locked_ = false;
    POINT saved_pointer_{};  ///< Screen position the pointer goes back to when it is let go
    POINT last_pointer_{};   ///< Client position that movement is counted from while the pointer is held
    /** Fullscreen or borderless: the window covers a monitor and its frame is saved. */
    bool is_covering_ = false;
    DWORD saved_style_ = 0;
    WINDOWPLACEMENT saved_placement_{};
    int show_command_ = SW_SHOWNORMAL;  ///< How show() brings the window up for the first time
    bool is_in_size_move_ = false;
    unsigned int held_buttons_ = 0;  ///< Bit per button, for mouse capture
    wchar_t high_surrogate_ = 0;
};

}  // namespace vne::xwin
