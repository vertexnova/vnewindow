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

namespace vne::xwin {

class NullNativeWindow;

/** @brief Headless window system for tests, CI and tools. Keeps its own clipboard. */
class NullPlatform final : public INativePlatform {
   public:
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

    /** @brief Called by a window that is going away. */
    void forget(const NullNativeWindow& window) noexcept;

   private:
    NullNativeWindow* focused_ = nullptr;
    std::string clipboard_;
};

}  // namespace vne::xwin
