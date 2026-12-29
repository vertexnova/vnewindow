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

#include <cstdint>
#include <vector>

struct wl_output;
struct wl_surface;
struct xdg_surface;
struct xdg_toplevel;
struct zwp_locked_pointer_v1;

namespace vne::xwin {

class WindowController;
class WaylandPlatform;

/**
 * @brief One xdg_toplevel.
 *
 * The client chooses its size except while the compositor dictates one (maximized, fullscreen,
 * tiled, interactive resize), and draws it at the scale of the outputs it is on.
 */
class WaylandNativeWindow final : public INativeWindow {
   public:
    WaylandNativeWindow(WindowController& controller, WaylandPlatform& platform) noexcept;
    ~WaylandNativeWindow() override;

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

    // Used by WaylandPlatform
    [[nodiscard]] WindowController& controller() const noexcept { return controller_; }
    [[nodiscard]] wl_surface* surface() const noexcept { return surface_; }
    void updateScale();
    void outputRemoved(wl_output* output);
    /** Makes the lock for WindowCursor::eDisabled anew while the window has the keyboard, or drops it. The compositor
     *  decides when it holds. */
    void updatePointerLock();

   private:
    /** The C listener functions; defined with the implementation. */
    friend struct WaylandWindowListeners;

    void applyConfigure(uint32_t serial);
    void applySize(WindowSize size);
    void updateSizeLimits();
    void updateOpaqueRegion();
    void flush();

    WindowController& controller_;
    WaylandPlatform& platform_;
    wl_surface* surface_ = nullptr;
    xdg_surface* xdg_surface_ = nullptr;
    xdg_toplevel* toplevel_ = nullptr;
    zwp_locked_pointer_v1* pointer_lock_ = nullptr;
    bool is_pointer_disabled_ = false;
    std::vector<wl_output*> outputs_;  ///< Outputs the surface is on
    int32_t scale_ = 1;

    WindowSize size_{};
    /** The size to return to when the compositor stops dictating one. */
    WindowSize floating_size_{};
    /** Collected from xdg_toplevel.configure until xdg_surface.configure applies it. */
    WindowSize pending_size_{};
    bool is_pending_fullscreen_ = false;
    bool is_pending_maximized_ = false;
    bool is_pending_suspended_ = false;

    /** Requested modes, ahead of the compositor's answer. */
    bool is_fullscreen_ = false;
    bool is_maximized_ = false;
    bool is_observed_fullscreen_ = false;
    bool is_observed_maximized_ = false;
    WindowMode cover_mode_ = WindowMode::eFullscreen;

    bool is_shown_ = false;
    bool is_configured_ = false;
    bool is_transparent_ = false;
};

}  // namespace vne::xwin
