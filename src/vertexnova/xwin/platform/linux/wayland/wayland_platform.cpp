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

#include "platform/linux/wayland/wayland_platform.h"

#include "platform/linux/wayland/wayland_map_key.h"
#include "platform/linux/wayland/wayland_window.h"

#include "common/window_controller.h"

#include <vertexnova/logging/logging.h>
#include <vertexnova/xwin/input_mapping.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <utility>

#include <poll.h>
#include <sys/mman.h>
#include <unistd.h>

#include <wayland-client.h>
#if VNE_XWIN_HAS_WAYLAND_CURSOR
#include <wayland-cursor.h>
#endif
#include <xkbcommon/xkbcommon.h>

#include "pointer-constraints-unstable-v1-client-protocol.h"
#include "relative-pointer-unstable-v1-client-protocol.h"
#include "xdg-shell-client-protocol.h"

namespace vne::xwin {

namespace {

CREATE_VNE_LOGGER_CATEGORY("vne.xwin.wayland")

constexpr uint32_t kCompositorVersion = 4U;
constexpr uint32_t kWmBaseVersion = 6U;
constexpr uint32_t kSeatVersion = 5U;
constexpr uint32_t kOutputVersion = 4U;
constexpr uint32_t kXkbEvdevOffset = 8U;
constexpr int kTextBufferSize = 32;
/** Scroll distance of one wheel notch on compositors that send no discrete steps. */
constexpr double kAxisUnitsPerNotch = 10.0;
constexpr int kDefaultCursorSize = 24;
constexpr double kMillihertzPerHertz = 1000.0;

}  // namespace

// -------------------------------------------------------------------------------------------------
// Listeners
// -------------------------------------------------------------------------------------------------

struct WaylandPlatformListeners {
    static WaylandPlatform& self(void* data) { return *static_cast<WaylandPlatform*>(data); }

    // -- Registry ---------------------------------------------------------------------------------

    static void global(void* data, wl_registry* registry, uint32_t name, const char* interface, uint32_t version) {
        WaylandPlatform& platform = self(data);
        const auto bind = [&](const wl_interface& wanted, uint32_t max_version) {
            return wl_registry_bind(registry, name, &wanted, std::min(version, max_version));
        };
        const auto is = [interface](const wl_interface& wanted) { return std::strcmp(interface, wanted.name) == 0; };

        if (is(wl_compositor_interface)) {
            platform.compositor_ = static_cast<wl_compositor*>(bind(wl_compositor_interface, kCompositorVersion));
        } else if (is(xdg_wm_base_interface)) {
            const auto known = static_cast<uint32_t>(xdg_wm_base_interface.version);
            platform.wm_base_ = static_cast<xdg_wm_base*>(bind(xdg_wm_base_interface, std::min(kWmBaseVersion, known)));
            xdg_wm_base_add_listener(platform.wm_base_, &s_wm_base_listener, data);
        } else if (is(wl_seat_interface) && platform.seat_ == nullptr) {
            platform.seat_ = static_cast<wl_seat*>(bind(wl_seat_interface, kSeatVersion));
            wl_seat_add_listener(platform.seat_, &s_seat_listener, data);
        } else if (is(wl_output_interface)) {
            auto output = std::make_unique<WaylandOutput>();
            output->output = static_cast<wl_output*>(bind(wl_output_interface, kOutputVersion));
            output->global_name = name;
            wl_output_add_listener(output->output, &s_output_listener, data);
            platform.outputs_.push_back(std::move(output));
        } else if (is(wl_shm_interface)) {
            platform.shm_ = static_cast<wl_shm*>(bind(wl_shm_interface, 1U));
        } else if (is(zwp_pointer_constraints_v1_interface)) {
            platform.constraints_ =
                static_cast<zwp_pointer_constraints_v1*>(bind(zwp_pointer_constraints_v1_interface, 1U));
        } else if (is(zwp_relative_pointer_manager_v1_interface)) {
            platform.relative_manager_ =
                static_cast<zwp_relative_pointer_manager_v1*>(bind(zwp_relative_pointer_manager_v1_interface, 1U));
        }
    }
    static void globalRemove(void* data, wl_registry*, uint32_t name) { self(data).removeOutput(name); }

    static void ping(void*, xdg_wm_base* base, uint32_t serial) { xdg_wm_base_pong(base, serial); }

    // -- Outputs ----------------------------------------------------------------------------------

    static WaylandOutput* find(void* data, wl_output* output) {
        for (const auto& entry : self(data).outputs_) {
            if (entry->output == output) {
                return entry.get();
            }
        }
        return nullptr;
    }
    static void geometry(void* data,
                         wl_output* output,
                         int32_t x,
                         int32_t y,
                         int32_t,
                         int32_t,
                         int32_t,
                         const char*,
                         const char*,
                         int32_t transform) {
        if (WaylandOutput* info = find(data, output)) {
            info->x = x;
            info->y = y;
            info->transform = transform;
        }
    }
    static void mode(void* data, wl_output* output, uint32_t flags, int32_t width, int32_t height, int32_t refresh) {
        if (WaylandOutput* info = find(data, output); info != nullptr && (flags & WL_OUTPUT_MODE_CURRENT) != 0U) {
            info->width = width;
            info->height = height;
            info->refresh_millihertz = refresh;
        }
    }
    static void outputDone(void* data, wl_output*) { self(data).updateScales(); }
    static void scale(void* data, wl_output* output, int32_t factor) {
        if (WaylandOutput* info = find(data, output); info != nullptr && factor > 0) {
            info->scale = factor;
        }
    }
#if defined(WL_OUTPUT_NAME_SINCE_VERSION)
    static void outputName(void* data, wl_output* output, const char* name) {
        if (WaylandOutput* info = find(data, output)) {
            info->name = name;
        }
    }
    static void outputDescription(void*, wl_output*, const char*) {}
#endif

    // -- Seat -------------------------------------------------------------------------------------

    static void capabilities(void* data, wl_seat* seat, uint32_t caps) {
        WaylandPlatform& platform = self(data);
        const bool keyboard = (caps & WL_SEAT_CAPABILITY_KEYBOARD) != 0U;
        const bool pointer = (caps & WL_SEAT_CAPABILITY_POINTER) != 0U;
        const bool touch = (caps & WL_SEAT_CAPABILITY_TOUCH) != 0U;

        if (keyboard && platform.keyboard_ == nullptr) {
            platform.keyboard_ = wl_seat_get_keyboard(seat);
            wl_keyboard_add_listener(platform.keyboard_, &s_keyboard_listener, data);
        } else if (!keyboard && platform.keyboard_ != nullptr) {
            wl_keyboard_destroy(platform.keyboard_);
            platform.keyboard_ = nullptr;
        }
        if (pointer && platform.pointer_ == nullptr) {
            platform.addPointer();
        } else if (!pointer && platform.pointer_ != nullptr) {
            platform.removePointer();
        }
        if (touch && platform.touch_ == nullptr) {
            platform.touch_ = wl_seat_get_touch(seat);
            wl_touch_add_listener(platform.touch_, &s_touch_listener, data);
        } else if (!touch && platform.touch_ != nullptr) {
            wl_touch_destroy(platform.touch_);
            platform.touch_ = nullptr;
        }
    }
    static void seatName(void*, wl_seat*, const char*) {}

    // -- Keyboard ---------------------------------------------------------------------------------

    static void keymap(void* data, wl_keyboard*, uint32_t format, int32_t fd, uint32_t size) {
        WaylandPlatform& platform = self(data);
        void* mapped = format == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 && size > 0U
                           ? mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0)
                           : MAP_FAILED;
        ::close(fd);
        if (mapped == MAP_FAILED) {
            return;
        }
        xkb_keymap* parsed = xkb_keymap_new_from_string(platform.xkb_context_,
                                                        static_cast<const char*>(mapped),
                                                        XKB_KEYMAP_FORMAT_TEXT_V1,
                                                        XKB_KEYMAP_COMPILE_NO_FLAGS);
        munmap(mapped, size);
        xkb_state* state = parsed != nullptr ? xkb_state_new(parsed) : nullptr;
        if (state == nullptr) {
            xkb_keymap_unref(parsed);
            return;
        }
        xkb_state_unref(platform.xkb_state_);
        xkb_keymap_unref(platform.xkb_keymap_);
        platform.xkb_keymap_ = parsed;
        platform.xkb_state_ = state;
    }
    static void keyboardEnter(void* data, wl_keyboard*, uint32_t, wl_surface* surface, wl_array*) {
        WaylandPlatform& platform = self(data);
        platform.keyboard_focus_ = surface;
        if (WaylandNativeWindow* window = platform.windowFor(surface)) {
            window->controller().notifyFocus(true);
            window->updatePointerLock();
        }
    }
    static void keyboardLeave(void* data, wl_keyboard*, uint32_t, wl_surface* surface) {
        WaylandPlatform& platform = self(data);
        platform.keyboard_focus_ = nullptr;
        if (WaylandNativeWindow* window = platform.windowFor(surface)) {
            window->controller().notifyFocus(false);
            window->updatePointerLock();
        }
    }
    static void key(void* data, wl_keyboard*, uint32_t, uint32_t, uint32_t key_code, uint32_t state) {
        self(data).handleKey(key_code, state == WL_KEYBOARD_KEY_STATE_PRESSED);
    }
    static void keyModifiers(
        void* data, wl_keyboard*, uint32_t, uint32_t depressed, uint32_t latched, uint32_t locked, uint32_t group) {
        WaylandPlatform& platform = self(data);
        platform.mods_depressed_ = depressed;
        platform.mods_latched_ = latched;
        platform.mods_locked_ = locked;
        if (platform.xkb_state_ != nullptr) {
            xkb_state_update_mask(platform.xkb_state_, depressed, latched, locked, 0U, 0U, group);
        }
    }
    static void repeatInfo(void*, wl_keyboard*, int32_t, int32_t) {}

    // -- Pointer ----------------------------------------------------------------------------------

    static void pointerEnter(
        void* data, wl_pointer*, uint32_t serial, wl_surface* surface, wl_fixed_t x, wl_fixed_t y) {
        WaylandPlatform& platform = self(data);
        platform.pointer_focus_ = surface;
        platform.pointer_enter_serial_ = serial;
        platform.pointer_x_ = wl_fixed_to_double(x);
        platform.pointer_y_ = wl_fixed_to_double(y);
        if (WaylandNativeWindow* window = platform.windowFor(surface)) {
            // The cursor over a surface is undefined until its client sets one.
            platform.applyCursor(*window);
            window->controller().dispatchMouseMove(platform.pointer_x_,
                                                   platform.pointer_y_,
                                                   platform.modifiers(*window));
        }
    }
    static void pointerLeave(void* data, wl_pointer*, uint32_t, wl_surface*) { self(data).pointer_focus_ = nullptr; }
    static void motion(void* data, wl_pointer*, uint32_t, wl_fixed_t x, wl_fixed_t y) {
        WaylandPlatform& platform = self(data);
        platform.pointer_x_ = wl_fixed_to_double(x);
        platform.pointer_y_ = wl_fixed_to_double(y);
        if (WaylandNativeWindow* window = platform.windowFor(platform.pointer_focus_)) {
            window->controller().dispatchMouseMove(platform.pointer_x_,
                                                   platform.pointer_y_,
                                                   platform.modifiers(*window));
        }
    }
    static void relativeMotion(void* data,
                               zwp_relative_pointer_v1*,
                               uint32_t,
                               uint32_t,
                               wl_fixed_t delta_x,
                               wl_fixed_t delta_y,
                               wl_fixed_t,
                               wl_fixed_t) {
        WaylandPlatform& platform = self(data);
        if (WaylandNativeWindow* window = platform.windowFor(platform.pointer_focus_)) {
            // Also sent while the pointer is free; the controller only counts it while it is locked.
            window->controller().dispatchMouseDelta(wl_fixed_to_double(delta_x),
                                                    wl_fixed_to_double(delta_y),
                                                    platform.modifiers(*window));
        }
    }
    static void button(void* data, wl_pointer*, uint32_t, uint32_t, uint32_t code, uint32_t state) {
        WaylandPlatform& platform = self(data);
        if (WaylandNativeWindow* window = platform.windowFor(platform.pointer_focus_)) {
            WindowController& controller = window->controller();
            controller.dispatchMouseButton(controller.mapButton(packWaylandNativeMouse(code)),
                                           state == WL_POINTER_BUTTON_STATE_PRESSED,
                                           platform.pointer_x_,
                                           platform.pointer_y_,
                                           platform.modifiers(*window));
        }
    }
    static void axis(void* data, wl_pointer* pointer, uint32_t, uint32_t which, wl_fixed_t value) {
        WaylandPlatform& platform = self(data);
        (which == WL_POINTER_AXIS_VERTICAL_SCROLL ? platform.scroll_y_ : platform.scroll_x_) +=
            wl_fixed_to_double(value);
        if (wl_pointer_get_version(pointer) < WL_POINTER_FRAME_SINCE_VERSION) {
            platform.flushScroll();
        }
    }
    static void frame(void* data, wl_pointer*) { self(data).flushScroll(); }
    static void axisSource(void*, wl_pointer*, uint32_t) {}
    static void axisStop(void*, wl_pointer*, uint32_t, uint32_t) {}
    static void axisDiscrete(void* data, wl_pointer*, uint32_t which, int32_t steps) {
        WaylandPlatform& platform = self(data);
        (which == WL_POINTER_AXIS_VERTICAL_SCROLL ? platform.scroll_steps_y_ : platform.scroll_steps_x_) += steps;
    }

    // -- Touch ------------------------------------------------------------------------------------

    static void emitTouch(WaylandPlatform& platform,
                          int32_t id,
                          const WaylandPlatform::Touch& point,
                          TouchPhase phase) {
        if (WaylandNativeWindow* window = platform.windowFor(point.surface)) {
            window->controller().dispatchTouch(static_cast<uint32_t>(id),
                                               point.x,
                                               point.y,
                                               phase,
                                               platform.modifiers(*window));
        }
    }
    static void touchDown(
        void* data, wl_touch*, uint32_t, uint32_t, wl_surface* surface, int32_t id, wl_fixed_t x, wl_fixed_t y) {
        WaylandPlatform& platform = self(data);
        const WaylandPlatform::Touch point{surface, wl_fixed_to_double(x), wl_fixed_to_double(y)};
        platform.touches_[id] = point;
        emitTouch(platform, id, point, TouchPhase::eDown);
    }
    static void touchUp(void* data, wl_touch*, uint32_t, uint32_t, int32_t id) {
        WaylandPlatform& platform = self(data);
        if (const auto it = platform.touches_.find(id); it != platform.touches_.end()) {
            emitTouch(platform, id, it->second, TouchPhase::eUp);
            platform.touches_.erase(it);
        }
    }
    static void touchMotion(void* data, wl_touch*, uint32_t, int32_t id, wl_fixed_t x, wl_fixed_t y) {
        WaylandPlatform& platform = self(data);
        if (const auto it = platform.touches_.find(id); it != platform.touches_.end()) {
            it->second.x = wl_fixed_to_double(x);
            it->second.y = wl_fixed_to_double(y);
            emitTouch(platform, id, it->second, TouchPhase::eMove);
        }
    }
    static void touchFrame(void*, wl_touch*) {}
    static void touchCancel(void* data, wl_touch*) {
        WaylandPlatform& platform = self(data);
        for (const auto& [id, point] : platform.touches_) {
            emitTouch(platform, id, point, TouchPhase::eUp);
        }
        platform.touches_.clear();
    }
    static void touchShape(void*, wl_touch*, int32_t, wl_fixed_t, wl_fixed_t) {}
    static void touchOrientation(void*, wl_touch*, int32_t, wl_fixed_t) {}

    /* Value-init then assign: avoids -Wmissing-field-initializers when protocols add members. */
    static inline const wl_registry_listener s_registry_listener = [] {
        wl_registry_listener listener{};
        listener.global = global;
        listener.global_remove = globalRemove;
        return listener;
    }();
    static inline const xdg_wm_base_listener s_wm_base_listener = [] {
        xdg_wm_base_listener listener{};
        listener.ping = ping;
        return listener;
    }();
    static inline const wl_output_listener s_output_listener = [] {
        wl_output_listener listener{};
        listener.geometry = geometry;
        listener.mode = mode;
        listener.done = outputDone;
        listener.scale = scale;
#if defined(WL_OUTPUT_NAME_SINCE_VERSION)
        listener.name = outputName;
        listener.description = outputDescription;
#endif
        return listener;
    }();
    static inline const wl_seat_listener s_seat_listener = [] {
        wl_seat_listener listener{};
        listener.capabilities = capabilities;
        listener.name = seatName;
        return listener;
    }();
    static inline const wl_keyboard_listener s_keyboard_listener = [] {
        wl_keyboard_listener listener{};
        listener.keymap = keymap;
        listener.enter = keyboardEnter;
        listener.leave = keyboardLeave;
        listener.key = key;
        listener.modifiers = keyModifiers;
        listener.repeat_info = repeatInfo;
        return listener;
    }();
    static inline const wl_pointer_listener s_pointer_listener = [] {
        wl_pointer_listener listener{};
        listener.enter = pointerEnter;
        listener.leave = pointerLeave;
        listener.motion = motion;
        listener.button = button;
        listener.axis = axis;
        listener.frame = frame;
        listener.axis_source = axisSource;
        listener.axis_stop = axisStop;
        listener.axis_discrete = axisDiscrete;
        return listener;
    }();
    static inline const zwp_relative_pointer_v1_listener s_relative_pointer_listener = {relativeMotion};
    static inline const wl_touch_listener s_touch_listener = [] {
        wl_touch_listener listener{};
        listener.down = touchDown;
        listener.up = touchUp;
        listener.motion = touchMotion;
        listener.frame = touchFrame;
        listener.cancel = touchCancel;
        listener.shape = touchShape;
        listener.orientation = touchOrientation;
        return listener;
    }();
};

// -------------------------------------------------------------------------------------------------
// Events
// -------------------------------------------------------------------------------------------------

WaylandNativeWindow* WaylandPlatform::windowFor(wl_surface* surface) const noexcept {
    const auto it = windows_.find(surface);
    return it != windows_.end() ? it->second : nullptr;
}

uint8_t WaylandPlatform::modifiers(const WaylandNativeWindow& window) const {
    return window.controller().mapModifiers(mapWaylandModifiers(mods_depressed_, mods_latched_, mods_locked_));
}

void WaylandPlatform::handleKey(uint32_t key, bool pressed) {
    WaylandNativeWindow* window = windowFor(keyboard_focus_);
    if (window == nullptr || xkb_state_ == nullptr) {
        return;
    }
    const xkb_keycode_t code = key + kXkbEvdevOffset;
    const xkb_layout_index_t layout = xkb_state_key_get_layout(xkb_state_, code);

    // Name the key by its unshifted symbol, as the X11 backend does, so that a press and its
    // release agree whatever happens to Shift in between.
    const xkb_keysym_t* symbols = nullptr;
    xkb_keysym_t symbol =
        xkb_keymap_key_get_syms_by_level(xkb_keymap_, code, layout, 0, &symbols) > 0 ? symbols[0] : XKB_KEY_NoSymbol;
    // Keypad keys carry their digit in the shifted column; report the digit whatever NumLock says.
    if (xkb_keymap_key_get_syms_by_level(xkb_keymap_, code, layout, 1, &symbols) > 0
        && ((symbols[0] >= XKB_KEY_KP_0 && symbols[0] <= XKB_KEY_KP_9) || symbols[0] == XKB_KEY_KP_Decimal)) {
        symbol = symbols[0];
    }

    WindowController& controller = window->controller();
    controller.dispatchKey(controller.mapKey(packXkbNativeKey(symbol)), pressed, modifiers(*window));
    if (pressed) {
        std::array<char, kTextBufferSize> text{};
        if (xkb_state_key_get_utf8(xkb_state_, code, text.data(), text.size()) > 0) {
            controller.dispatchText(text.data());
        }
    }
}

void WaylandPlatform::addPointer() {
    pointer_ = wl_seat_get_pointer(seat_);
    wl_pointer_add_listener(pointer_, &WaylandPlatformListeners::s_pointer_listener, this);
    for (const auto& [surface, window] : windows_) {
        window->updatePointerLock();
    }
}

void WaylandPlatform::removePointer() {
    if (!pointer_) {
        return;
    }
    wl_pointer* removed = pointer_;
    pointer_ = nullptr;
    pointer_focus_ = nullptr;
    // A lock belongs to the pointer it was made for.
    for (const auto& [surface, window] : windows_) {
        window->updatePointerLock();
    }
    if (relative_pointer_) {
        zwp_relative_pointer_v1_destroy(relative_pointer_);
        relative_pointer_ = nullptr;
    }
    wl_pointer_destroy(removed);
}

void WaylandPlatform::flushScroll() {
    // Wayland counts down and right as positive; events count up and left.
    const double x = scroll_steps_x_ != 0 ? static_cast<double>(scroll_steps_x_) : scroll_x_ / kAxisUnitsPerNotch;
    const double y = scroll_steps_y_ != 0 ? static_cast<double>(scroll_steps_y_) : scroll_y_ / kAxisUnitsPerNotch;
    scroll_x_ = scroll_y_ = 0.0;
    scroll_steps_x_ = scroll_steps_y_ = 0;
    if (WaylandNativeWindow* window = windowFor(pointer_focus_)) {
        window->controller().dispatchScroll(static_cast<float>(-x),
                                            static_cast<float>(-y),
                                            pointer_x_,
                                            pointer_y_,
                                            modifiers(*window));
    }
}

void WaylandPlatform::updateScales() {
    // A live-resize callback may open or remove windows, so walk a copy.
    const auto windows = windows_;
    for (const auto& [surface, window] : windows) {
        window->updateScale();
    }
}

void WaylandPlatform::removeOutput(uint32_t global_name) {
    const auto it = std::find_if(outputs_.begin(), outputs_.end(), [global_name](const auto& output) {
        return output->global_name == global_name;
    });
    if (it == outputs_.end()) {
        return;
    }
    for (const auto& [surface, window] : windows_) {
        window->outputRemoved((*it)->output);
    }
    wl_output_destroy((*it)->output);
    outputs_.erase(it);
    updateScales();
}

void WaylandPlatform::pumpEvents() {
    if (!display_ || is_connection_lost_) {
        return;
    }
    // wl_display_dispatch() blocks until an event arrives, which would stall a render loop.
    // Read only what the socket already holds, using the prepare_read protocol so that other
    // readers of this display (e.g. the Vulkan/EGL WSI) stay safe.
    while (wl_display_prepare_read(display_) != 0) {
        wl_display_dispatch_pending(display_);
    }
    wl_display_flush(display_);
    pollfd descriptor{wl_display_get_fd(display_), POLLIN, 0};
    if (poll(&descriptor, 1, 0) > 0) {
        wl_display_read_events(display_);
    } else {
        wl_display_cancel_read(display_);
    }
    wl_display_dispatch_pending(display_);

    if (const int error = wl_display_get_error(display_); error != 0) {
        VNE_LOG_ERROR << "Lost the connection to the compositor: " << std::strerror(error);
        is_connection_lost_ = true;
        // Each window leaves windows_ as it is destroyed, so walk a copy.
        const auto windows = windows_;
        for (const auto& [surface, window] : windows) {
            window->controller().notifyDestroyed();
        }
    }
}

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

WaylandPlatform::~WaylandPlatform() {
    disconnect();
}

bool WaylandPlatform::connect(std::string& error) {
    display_ = wl_display_connect(nullptr);
    if (!display_) {
        error = "Cannot connect to a Wayland compositor. Is WAYLAND_DISPLAY set?";
        return false;
    }
    is_connection_lost_ = false;
    xkb_context_ = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    registry_ = wl_display_get_registry(display_);
    wl_registry_add_listener(registry_, &WaylandPlatformListeners::s_registry_listener, this);

    // The first roundtrip lists the globals, the second delivers what they announce about themselves.
    if (!xkb_context_ || wl_display_roundtrip(display_) < 0 || wl_display_roundtrip(display_) < 0) {
        error = "The Wayland connection failed during setup.";
        disconnect();
        return false;
    }
    if (!compositor_ || !wm_base_) {
        error = "The compositor lacks wl_compositor or xdg_wm_base.";
        disconnect();
        return false;
    }

#if VNE_XWIN_HAS_WAYLAND_CURSOR
    if (shm_) {
        const char* size_text = std::getenv("XCURSOR_SIZE");
        const int size = size_text != nullptr ? std::atoi(size_text) : 0;
        cursor_scale_ = scaleOf({});
        cursor_theme_ = wl_cursor_theme_load(std::getenv("XCURSOR_THEME"),
                                             (size > 0 ? size : kDefaultCursorSize) * cursor_scale_,
                                             shm_);
        if (cursor_theme_) {
            cursor_surface_ = wl_compositor_create_surface(compositor_);
        }
    }
#endif
    return true;
}

void WaylandPlatform::destroyInputDevices() {
    if (keyboard_) {
        wl_keyboard_destroy(keyboard_);
        keyboard_ = nullptr;
    }
    removePointer();
    if (touch_) {
        wl_touch_destroy(touch_);
        touch_ = nullptr;
    }
    keyboard_focus_ = nullptr;
    pointer_focus_ = nullptr;
    touches_.clear();
}

void WaylandPlatform::disconnect() {
    if (!display_) {
        return;
    }
    destroyInputDevices();
    xkb_state_unref(xkb_state_);
    xkb_state_ = nullptr;
    xkb_keymap_unref(xkb_keymap_);
    xkb_keymap_ = nullptr;
    xkb_context_unref(xkb_context_);
    xkb_context_ = nullptr;

    if (cursor_surface_) {
        wl_surface_destroy(cursor_surface_);
        cursor_surface_ = nullptr;
    }
#if VNE_XWIN_HAS_WAYLAND_CURSOR
    if (cursor_theme_) {
        wl_cursor_theme_destroy(cursor_theme_);
        cursor_theme_ = nullptr;
    }
#endif
    for (const auto& output : outputs_) {
        wl_output_destroy(output->output);
    }
    outputs_.clear();
    if (constraints_) {
        zwp_pointer_constraints_v1_destroy(constraints_);
        constraints_ = nullptr;
    }
    if (relative_manager_) {
        zwp_relative_pointer_manager_v1_destroy(relative_manager_);
        relative_manager_ = nullptr;
    }
    if (shm_) {
        wl_shm_destroy(shm_);
        shm_ = nullptr;
    }
    if (seat_) {
        wl_seat_destroy(seat_);
        seat_ = nullptr;
    }
    if (wm_base_) {
        xdg_wm_base_destroy(wm_base_);
        wm_base_ = nullptr;
    }
    if (compositor_) {
        wl_compositor_destroy(compositor_);
        compositor_ = nullptr;
    }
    if (registry_) {
        wl_registry_destroy(registry_);
        registry_ = nullptr;
    }
    wl_display_flush(display_);
    wl_display_disconnect(display_);
    display_ = nullptr;
}

std::unique_ptr<INativeWindow> WaylandPlatform::createWindow(WindowController& controller) {
    return std::make_unique<WaylandNativeWindow>(controller, *this);
}

// -------------------------------------------------------------------------------------------------
// Used by WaylandNativeWindow
// -------------------------------------------------------------------------------------------------

void WaylandPlatform::addWindow(wl_surface* surface, WaylandNativeWindow* window) {
    windows_[surface] = window;
}

void WaylandPlatform::removeWindow(wl_surface* surface) noexcept {
    windows_.erase(surface);
    if (keyboard_focus_ == surface) {
        keyboard_focus_ = nullptr;
    }
    if (pointer_focus_ == surface) {
        pointer_focus_ = nullptr;
    }
    std::erase_if(touches_, [surface](const auto& entry) { return entry.second.surface == surface; });
}

int32_t WaylandPlatform::scaleOf(const std::vector<wl_output*>& entered) const noexcept {
    int32_t scale = 1;
    for (const auto& output : outputs_) {
        if (entered.empty() || std::find(entered.begin(), entered.end(), output->output) != entered.end()) {
            scale = std::max(scale, output->scale);
        }
    }
    return scale;
}

wl_output* WaylandPlatform::output(uint32_t index) const noexcept {
    return index < outputs_.size() ? outputs_[index]->output : nullptr;
}

void WaylandPlatform::applyCursor(const WaylandNativeWindow& window) {
    if (!pointer_ || pointer_focus_ != window.surface()) {
        return;
    }
#if VNE_XWIN_HAS_WAYLAND_CURSOR
    if (window.controller().cursor() != WindowCursor::eNormal) {
        wl_pointer_set_cursor(pointer_, pointer_enter_serial_, nullptr, 0, 0);
        return;
    }
    if (!cursor_theme_ || !cursor_surface_) {
        return;
    }
    wl_cursor* cursor = wl_cursor_theme_get_cursor(cursor_theme_, "default");
    if (!cursor) {
        cursor = wl_cursor_theme_get_cursor(cursor_theme_, "left_ptr");
    }
    if (!cursor || cursor->image_count == 0U) {
        return;
    }
    wl_cursor_image* image = cursor->images[0];
    wl_surface_set_buffer_scale(cursor_surface_, cursor_scale_);
    wl_surface_attach(cursor_surface_, wl_cursor_image_get_buffer(image), 0, 0);
    wl_surface_damage(cursor_surface_, 0, 0, INT32_MAX, INT32_MAX);
    wl_surface_commit(cursor_surface_);
    wl_pointer_set_cursor(pointer_,
                          pointer_enter_serial_,
                          cursor_surface_,
                          static_cast<int32_t>(image->hotspot_x) / cursor_scale_,
                          static_cast<int32_t>(image->hotspot_y) / cursor_scale_);
#endif
}

zwp_locked_pointer_v1* WaylandPlatform::lockPointer(wl_surface* surface) {
    if (!constraints_ || !relative_manager_) {
        if (!has_warned_no_lock_) {
            has_warned_no_lock_ = true;
            VNE_LOG_WARN << "vne::xwin: this Wayland compositor cannot lock the pointer; eDisabled only hides it.";
        }
        return nullptr;
    }
    if (!pointer_) {
        return nullptr;  // addPointer() asks again
    }
    if (!relative_pointer_) {
        relative_pointer_ = zwp_relative_pointer_manager_v1_get_relative_pointer(relative_manager_, pointer_);
        zwp_relative_pointer_v1_add_listener(relative_pointer_,
                                             &WaylandPlatformListeners::s_relative_pointer_listener,
                                             this);
    }
    return zwp_pointer_constraints_v1_lock_pointer(constraints_,
                                                   surface,
                                                   pointer_,
                                                   nullptr,
                                                   ZWP_POINTER_CONSTRAINTS_V1_LIFETIME_PERSISTENT);
}

// -------------------------------------------------------------------------------------------------
// System
// -------------------------------------------------------------------------------------------------

void WaylandPlatform::focusWindow(INativeWindow& /*window*/) {
    // Only the compositor moves the focus.
}

void WaylandPlatform::setClipboardText(const std::string& /*utf8_text*/) {}

std::string WaylandPlatform::clipboardText() {
    return {};
}

// -------------------------------------------------------------------------------------------------
// Getters
// -------------------------------------------------------------------------------------------------

WindowAPI WaylandPlatform::api() const noexcept {
    return WindowAPI::eWaylandWindow;
}

std::string WaylandPlatform::info() const {
    return "Linux Wayland (xdg-shell)";
}

WindowCapabilities WaylandPlatform::capabilities() const {
    WindowCapabilities caps;
    caps.multiple_windows = true;
    caps.monitors = !outputs_.empty();
    caps.resize = true;
    caps.resizable = true;
    caps.minimize = true;
    caps.maximize = true;
    caps.fullscreen = true;
    caps.transparency = true;
    caps.cursor = cursor_theme_ != nullptr;
    caps.text_input = true;
    return caps;
}

std::vector<MonitorInfo> WaylandPlatform::monitors() const {
    std::vector<MonitorInfo> result;
    for (const auto& output : outputs_) {
        MonitorInfo info;
        info.index = static_cast<uint32_t>(result.size());
        info.name = output->name.empty() ? "Wayland output " + std::to_string(info.index) : output->name;
        // Odd transforms are the quarter turns. Wayland window sizes are pixels divided by the scale.
        const bool turned = (output->transform % 2) != 0;
        const int32_t width = (turned ? output->height : output->width) / output->scale;
        const int32_t height = (turned ? output->width : output->height) / output->scale;
        info.bounds = {{output->x, output->y}, {static_cast<uint32_t>(width), static_cast<uint32_t>(height)}};
        info.work_area = info.bounds;
        info.dpi_scale = static_cast<float>(output->scale);
        info.refresh_rate_hz = static_cast<uint32_t>(std::lround(output->refresh_millihertz / kMillihertzPerHertz));
        info.is_primary = result.empty();  // Wayland names none
        result.push_back(std::move(info));
    }
    return result;
}

}  // namespace vne::xwin
