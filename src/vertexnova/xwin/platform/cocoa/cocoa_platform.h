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

#include <string>
#include <vector>

namespace vne::xwin {

/** @brief The AppKit application. Everything here runs on the main thread. */
class CocoaPlatform final : public INativePlatform {
   public:
    ~CocoaPlatform() override = default;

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
};

}  // namespace vne::xwin
