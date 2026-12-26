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

#include <emscripten/html5.h>

#include <string>
#include <vector>

namespace vne::xwin {

class WasmNativeWindow;

/**
 * @brief The browser page. One canvas, or several when the page provides a `window.VneShell`.
 *
 * Events arrive through browser callbacks, so there is no queue to pump. The keyboard is read from
 * the page and routed to the focused window.
 */
class WasmPlatform final : public INativePlatform {
   public:
    ~WasmPlatform() override;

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

    // Used by WasmNativeWindow
    void addWindow(WasmNativeWindow* window);
    void removeWindow(WasmNativeWindow* window) noexcept;
    void focus(WasmNativeWindow& window);
    /** @brief True while a window draws into the page's own `#canvas`. */
    [[nodiscard]] bool hasPrimary() const noexcept;

   private:
    static EM_BOOL keyCallback(int event_type, const EmscriptenKeyboardEvent* event, void* user_data);
    static EM_BOOL visibilityCallback(int event_type, const EmscriptenVisibilityChangeEvent* event, void* user_data);
    static EM_BOOL resizeCallback(int event_type, const EmscriptenUiEvent* event, void* user_data);

    bool is_connected_ = false;
    std::vector<WasmNativeWindow*> windows_;
    WasmNativeWindow* focused_ = nullptr;
};

}  // namespace vne::xwin
