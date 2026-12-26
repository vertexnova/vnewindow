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

namespace vne::xwin {

class NullPlatform;
class WindowController;

/** @brief Headless window: every request succeeds at once and is reported straight back. */
class NullNativeWindow final : public INativeWindow {
   public:
    NullNativeWindow(WindowController& controller, NullPlatform& platform) noexcept;
    ~NullNativeWindow() override;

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

    /** @brief Stands in for the window system's focus change. */
    void setFocused(bool focused);

   private:
    WindowController& controller_;
    NullPlatform& platform_;
};

}  // namespace vne::xwin
