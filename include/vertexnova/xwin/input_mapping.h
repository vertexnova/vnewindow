#pragma once
/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   May 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

/** @file input_mapping.h Native input values -> vne::events types, with optional per-window overrides.
 *
 * Built-in tables cover Win32, Cocoa, X11 and Wayland. UIKit uses the Cocoa tables. The web backend
 * reads DOM strings and Android hosts report vne::events values (window_host.h), so neither uses these hooks.
 */

#include "vertexnova/xwin/xwin_export.h"
#include "vertexnova/xwin/xwin_types.h"

#include <vertexnova/events/types.h>

#include <cstdint>
#include <functional>

namespace vne::xwin {

/**
 * Optional per-window translation hooks. An empty slot, or a key/button hook returning eUnknown,
 * falls back to the built-in platform table. A modifier hook, when set, is used as is.
 *
 * What the native value holds depends on the WindowAPI passed with it:
 *
 * - eWin32Window: key: bits 0-15 virtual key, 16-23 scan code, bit 24 extended key. Button: bits 0-31
 *   window message, 32-63 WPARAM. Modifiers: a ModifierKey byte.
 * - eCocoaWindow: NSEvent.keyCode, NSEvent.buttonNumber, NSEvent.modifierFlags.
 * - eX11Window: KeySym, button counted from 1, event state.
 * - eWaylandWindow: xkb_keysym_t, evdev button code such as BTN_LEFT, a ModifierKey byte.
 */
struct WindowInputMapping {
    std::function<vne::events::KeyCode(WindowAPI api, uint64_t native_key_packed)> native_key_to_events;

    std::function<vne::events::MouseButton(WindowAPI api, uint64_t native_mouse_packed)> native_mouse_to_events;

    /** Takes the platform modifier bits and returns a ModifierKey byte. */
    std::function<uint8_t(WindowAPI api, uint64_t native_modifiers_packed)> native_modifiers_to_events;
};

// -----------------------------------------------------------------------------
// Mapping API (built-in tables + optional WindowInputMapping from WindowDescriptor::input_mapping)
// -----------------------------------------------------------------------------

/** Uses mapping from WindowDescriptor when `mapping` is non-null; otherwise built-ins only. */
[[nodiscard]] VNE_XWIN_API vne::events::KeyCode mapNativeKeyToEvents(WindowAPI api,
                                                                     uint64_t native_key_packed,
                                                                     const WindowInputMapping* mapping = nullptr);

[[nodiscard]] VNE_XWIN_API vne::events::MouseButton mapNativeMouseToEvents(WindowAPI api,
                                                                           uint64_t native_mouse_packed,
                                                                           const WindowInputMapping* mapping = nullptr);

[[nodiscard]] VNE_XWIN_API std::uint8_t mapNativeModifiersToEvents(WindowAPI api,
                                                                   std::uint64_t native_modifiers_packed,
                                                                   const WindowInputMapping* mapping = nullptr);

/** Built-in tables only (ignores WindowInputMapping). */
[[nodiscard]] VNE_XWIN_API vne::events::KeyCode mapNativeKeyToEventsDefault(WindowAPI api,
                                                                            uint64_t native_key_packed) noexcept;

}  // namespace vne::xwin
