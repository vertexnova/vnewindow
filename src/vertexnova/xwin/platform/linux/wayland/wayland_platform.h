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

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct wl_compositor;
struct wl_cursor_theme;
struct wl_display;
struct wl_keyboard;
struct wl_output;
struct wl_pointer;
struct wl_registry;
struct wl_seat;
struct wl_shm;
struct wl_surface;
struct wl_touch;
struct xdg_wm_base;
struct xkb_context;
struct xkb_keymap;
struct xkb_state;
struct zwp_locked_pointer_v1;
struct zwp_pointer_constraints_v1;
struct zwp_relative_pointer_manager_v1;
struct zwp_relative_pointer_v1;

namespace vne::xwin {

class WaylandNativeWindow;

/** @brief One wl_output as the compositor describes it. */
struct WaylandOutput {
    wl_output* output = nullptr;
    uint32_t global_name = 0;
    int32_t x = 0;
    int32_t y = 0;
    int32_t width = 0;  ///< Current mode, in pixels
    int32_t height = 0;
    int32_t transform = 0;
    int32_t refresh_millihertz = 0;
    int32_t scale = 1;
    std::string name;
};

/**
 * @brief Connection to a Wayland compositor (xdg-shell).
 *
 * It owns the one seat and routes each input event to the window whose surface the compositor
 * named. Wayland gives clients no window positions, stacking or icons, and this backend reports
 * those as unavailable.
 */
class WaylandPlatform final : public INativePlatform {
   public:
    ~WaylandPlatform() override;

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

    // Used by WaylandNativeWindow
    void addWindow(wl_surface* surface, WaylandNativeWindow* window);
    void removeWindow(wl_surface* surface) noexcept;
    [[nodiscard]] wl_display* display() const noexcept { return display_; }
    [[nodiscard]] wl_compositor* compositor() const noexcept { return compositor_; }
    [[nodiscard]] xdg_wm_base* wmBase() const noexcept { return wm_base_; }
    /** @brief The largest scale among @p entered, or among all outputs when it is empty. */
    [[nodiscard]] int32_t scaleOf(const std::vector<wl_output*>& entered) const noexcept;
    /** @brief The output of monitors()[index], or nullptr to leave the choice to the compositor. */
    [[nodiscard]] wl_output* output(uint32_t index) const noexcept;
    /** @brief Shows the window's cursor if the pointer is over it. */
    void applyCursor(const WaylandNativeWindow& window);
    /** @return nullptr without a pointer, or when the compositor cannot lock it and report its movement. */
    [[nodiscard]] zwp_locked_pointer_v1* lockPointer(wl_surface* surface);

   private:
    /** The C listener functions; defined with the implementation. */
    friend struct WaylandPlatformListeners;

    struct Touch {
        wl_surface* surface = nullptr;
        double x = 0.0;
        double y = 0.0;
    };

    [[nodiscard]] WaylandNativeWindow* windowFor(wl_surface* surface) const noexcept;
    [[nodiscard]] uint8_t modifiers(const WaylandNativeWindow& window) const;
    void handleKey(uint32_t key, bool pressed);
    void flushScroll();
    void updateScales();
    void removeOutput(uint32_t global_name);
    void addPointer();
    void removePointer();
    void destroyInputDevices();

    wl_display* display_ = nullptr;
    wl_registry* registry_ = nullptr;
    wl_compositor* compositor_ = nullptr;
    xdg_wm_base* wm_base_ = nullptr;
    wl_seat* seat_ = nullptr;
    wl_keyboard* keyboard_ = nullptr;
    wl_pointer* pointer_ = nullptr;
    wl_touch* touch_ = nullptr;
    wl_shm* shm_ = nullptr;
    zwp_pointer_constraints_v1* constraints_ = nullptr;
    zwp_relative_pointer_manager_v1* relative_manager_ = nullptr;
    zwp_relative_pointer_v1* relative_pointer_ = nullptr;
    wl_cursor_theme* cursor_theme_ = nullptr;
    wl_surface* cursor_surface_ = nullptr;
    int32_t cursor_scale_ = 1;

    xkb_context* xkb_context_ = nullptr;
    xkb_keymap* xkb_keymap_ = nullptr;
    xkb_state* xkb_state_ = nullptr;
    uint32_t mods_depressed_ = 0;
    uint32_t mods_latched_ = 0;
    uint32_t mods_locked_ = 0;

    wl_surface* keyboard_focus_ = nullptr;
    wl_surface* pointer_focus_ = nullptr;
    uint32_t pointer_enter_serial_ = 0;
    double pointer_x_ = 0.0;
    double pointer_y_ = 0.0;
    /** Scrolling gathered until the pointer frame ends. */
    double scroll_x_ = 0.0;
    double scroll_y_ = 0.0;
    int32_t scroll_steps_x_ = 0;
    int32_t scroll_steps_y_ = 0;

    bool is_connection_lost_ = false;
    bool has_warned_no_lock_ = false;
    std::vector<std::unique_ptr<WaylandOutput>> outputs_;
    std::unordered_map<wl_surface*, WaylandNativeWindow*> windows_;
    std::unordered_map<int32_t, Touch> touches_;
};

}  // namespace vne::xwin
