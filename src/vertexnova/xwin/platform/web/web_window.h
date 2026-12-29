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

#include <emscripten/html5.h>

#include <string>

namespace vne::xwin {

class WebPlatform;
class WindowController;

/**
 * @brief One canvas. The first window uses the page's `#canvas`; with a `window.VneShell`, the
 * shell creates a panel and a canvas for each window and decides where they sit.
 */
class WebNativeWindow final : public INativeWindow {
   public:
    WebNativeWindow(WindowController& controller, WebPlatform& platform) noexcept;
    ~WebNativeWindow() override;

    [[nodiscard]] bool create(const WindowDescriptor& descriptor, std::string& error) override;
    void destroy() override;
    void show() override {}
    void hide() override {}

    void setTitle(const std::string& utf8_title) override;
    void setMode(WindowMode mode, uint32_t monitor) override;
    void setPosition(int32_t x, int32_t y) override;
    void setSize(uint32_t width, uint32_t height) override;
    void setLimits(const WindowLimits& /*limits*/) override {}
    void setResizable(bool /*enabled*/) override {}
    void setAlwaysOnTop(bool /*enabled*/) override {}
    void setCursor(WindowCursor cursor) override;
    void setIcon(std::span<const uint8_t> /*rgba*/, uint32_t /*width*/, uint32_t /*height*/) override {}
    void minimize() override {}
    void restore() override {}

    [[nodiscard]] NativeWindowHandle nativeHandle() const override;

    // Used by WebPlatform and the shell
    [[nodiscard]] WindowController& controller() const noexcept { return controller_; }
    [[nodiscard]] bool isPrimary() const noexcept { return is_primary_; }
    void focusElement() const;
    void pageResized();
    void checkPixelRatio();
    /** @brief Takes a new size in CSS pixels and fits the canvas drawing buffer to it. */
    void applySize(uint32_t width, uint32_t height);

   private:
    static EM_BOOL mouseCallback(int event_type, const EmscriptenMouseEvent* event, void* user_data);
    static EM_BOOL wheelCallback(int event_type, const EmscriptenWheelEvent* event, void* user_data);
    static EM_BOOL touchCallback(int event_type, const EmscriptenTouchEvent* event, void* user_data);
    static EM_BOOL fullscreenCallback(int event_type, const EmscriptenFullscreenChangeEvent* event, void* user_data);

    void setCallbacks(bool enabled);
    /** Tells the controller whether the browser holds the pointer; it may let go at any time. */
    bool updatePointerLock();

    WindowController& controller_;
    WebPlatform& platform_;
    int shell_id_ = 0;
    std::string selector_;
    bool is_created_ = false;
    bool is_primary_ = false;
    bool is_in_shell_ = false;
    bool is_fullscreen_ = false;
    bool is_pointer_disabled_ = false;
    WindowMode requested_mode_ = WindowMode::eWindowed;
    uint32_t width_ = 0;           ///< CSS pixels
    uint32_t height_ = 0;          ///< CSS pixels
    uint32_t windowed_width_ = 0;  ///< Size to return to from fullscreen
    uint32_t windowed_height_ = 0;
    float pixel_ratio_ = 0.0F;
};

}  // namespace vne::xwin
