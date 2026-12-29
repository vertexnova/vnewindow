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

#include "common/native_platform.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <string>
#include <vector>

namespace vne::xwin {

class Win32NativeWindow;

/**
 * @brief The thread's Win32 message queue. Makes the process per-monitor DPI aware, so window
 * sizes, positions and mouse coordinates are all physical pixels.
 */
class Win32Platform final : public INativePlatform {
   public:
    static constexpr const wchar_t* kWindowClass = L"VneXWinWnd";

    ~Win32Platform() override;

    [[nodiscard]] bool connect(std::string& error) override;
    void disconnect() override;
    [[nodiscard]] std::unique_ptr<INativeWindow> createWindow(WindowController& controller) override;
    void pumpEvents() override;
    void focusWindow(INativeWindow& window) override;

    void setClipboardText(const std::string& utf8_text) override;
    [[nodiscard]] std::string clipboardText() override;

    [[nodiscard]] WindowAPI api() const noexcept override;
    [[nodiscard]] std::string info() const override;
    [[nodiscard]] WindowCapabilities capabilities() const override;
    [[nodiscard]] std::vector<MonitorInfo> monitors() const override;

    // Used by Win32NativeWindow
    /** @brief DPI of the monitor a window is on; 96 where Windows cannot tell. */
    [[nodiscard]] static UINT dpiOf(HWND window) noexcept;
    /** @brief Grows a client rectangle into the window frame around it. */
    static void frameFromClient(RECT& rect, DWORD style, DWORD ex_style, UINT dpi) noexcept;
    /** @brief The window that holds the pointer, or nullptr; pumpEvents() keeps the pointer centered in it. */
    void setPointerOwner(Win32NativeWindow* window) noexcept { pointer_owner_ = window; }
    [[nodiscard]] Win32NativeWindow* pointerOwner() const noexcept { return pointer_owner_; }

   private:
    /** Hidden; owns the clipboard so that it survives the application's windows. */
    HWND helper_ = nullptr;
    Win32NativeWindow* pointer_owner_ = nullptr;
    bool is_class_registered_ = false;
};

[[nodiscard]] std::wstring utf8ToWide(const std::string& utf8);
[[nodiscard]] std::string wideToUtf8(const wchar_t* wide);

}  // namespace vne::xwin
