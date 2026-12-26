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

#include <X11/Xlib.h>

#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace vne::xwin {

class X11NativeWindow;

/** Item sizes of a window property, in bits. Xlib passes 32-bit items as long, whatever its size. */
inline constexpr int kX11Format8 = 8;
inline constexpr int kX11Format32 = 32;
/** Depth of a visual with an alpha channel. */
inline constexpr int kX11ArgbDepth = 32;

/** @brief Atoms interned once per connection. */
struct X11Atoms {
    Atom wm_delete_window = 0;
    Atom net_wm_sync_request = 0;
    Atom net_wm_sync_request_counter = 0;
    Atom wm_state = 0;
    Atom net_wm_name = 0;
    Atom net_wm_pid = 0;
    Atom net_wm_icon = 0;
    Atom net_wm_state = 0;
    Atom net_wm_state_fullscreen = 0;
    Atom net_wm_state_maximized_vert = 0;
    Atom net_wm_state_maximized_horz = 0;
    Atom net_wm_state_above = 0;
    Atom net_wm_state_hidden = 0;
    Atom net_frame_extents = 0;
    Atom net_active_window = 0;
    Atom net_wm_user_time = 0;
    Atom net_workarea = 0;
    Atom net_current_desktop = 0;
    Atom motif_wm_hints = 0;
    Atom utf8_string = 0;
    Atom targets = 0;
    Atom clipboard = 0;
    Atom incr = 0;
    Atom clipboard_property = 0;
};

/**
 * @brief Xlib connection. The display has one event queue for all windows, so only this class reads
 * it and routes each event to its window.
 */
class X11Platform final : public INativePlatform {
   public:
    ~X11Platform() override;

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

    // Used by X11NativeWindow
    void addWindow(::Window id, X11NativeWindow* window);
    void removeWindow(::Window id) noexcept;
    [[nodiscard]] Display* display() const noexcept { return display_; }
    [[nodiscard]] int screen() const noexcept { return screen_; }
    [[nodiscard]] ::Window root() const noexcept { return root_; }
    [[nodiscard]] const X11Atoms& atoms() const noexcept { return atoms_; }
    [[nodiscard]] void* xcbConnection() const noexcept { return xcb_connection_; }
    [[nodiscard]] float scale() const noexcept { return scale_; }
    [[nodiscard]] bool compositorActive() const;
    /** @brief Items of a format-32 window property; empty if it is absent. */
    [[nodiscard]] std::vector<unsigned long> property(::Window window, Atom name, Atom type) const;
    /** @brief Replaces a format-32 window property. */
    void setProperty(::Window window, Atom name, Atom type, std::span<const unsigned long> items) const;
    /** @brief True when the server can synchronize resizes with the window manager. */
    [[nodiscard]] bool hasSyncExtension() const noexcept { return has_sync_extension_; }
    /** @brief Sends an EWMH request to the window manager. */
    void sendRootMessage(::Window window, Atom type, long data0, long data1 = 0, long data2 = 0, long data3 = 0) const;

   private:
    void internAtoms();
    void readScale();
    void handleSelectionRequest(const XSelectionRequestEvent& request);

    Display* display_ = nullptr;
    bool has_sync_extension_ = false;
    int screen_ = 0;
    ::Window root_ = 0;
    /** Never mapped; owns the clipboard so that it survives the application's windows. */
    ::Window helper_ = 0;
    void* xcb_connection_ = nullptr;
    X11Atoms atoms_{};
    float scale_ = 1.0F;
    std::string clipboard_;
    std::unordered_map<::Window, X11NativeWindow*> windows_;
};

}  // namespace vne::xwin
