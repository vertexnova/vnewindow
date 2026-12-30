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

#include "vertexnova/xwin/input_mapping.h"

#include "common/input_mapping_utils.h"

#if VNE_XWIN_HAS_WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include "platform/win32/win32_map_key.h"
#endif
#if VNE_XWIN_HAS_COCOA || VNE_XWIN_HAS_UIKIT
#include "platform/cocoa/cocoa_map_key.h"
#endif
#if VNE_XWIN_HAS_X11
#include <X11/Xlib.h>
#include "platform/linux/x11/x11_map_key.h"
#endif
#if VNE_XWIN_HAS_WAYLAND
#include <linux/input-event-codes.h>
#include "platform/linux/wayland/wayland_map_key.h"
#endif

namespace vne::xwin {

using vne::events::KeyCode;
using vne::events::MouseButton;

namespace {
[[maybe_unused]] constexpr std::uint64_t kLowByteMask = 0xFFu;
[[maybe_unused]] constexpr std::uint64_t kLow16Mask = 0xFFFFu;
[[maybe_unused]] constexpr std::uint64_t kLow32Mask = 0xFFFFFFFFu;
[[maybe_unused]] constexpr std::uint8_t kMouseButtonMask = 7U;

#if VNE_XWIN_HAS_X11
constexpr unsigned int kX11BackButton = 8U;
constexpr unsigned int kX11ForwardButton = 9U;

MouseButton mapX11NativeButtonToMouse(unsigned int b) {
    switch (b) {
        case 1U:
            return MouseButton::eLeft;
        case 2U:
            return MouseButton::eMiddle;
        case 3U:
            return MouseButton::eRight;
        case kX11BackButton:
            return MouseButton::eButton3;
        case kX11ForwardButton:
            return MouseButton::eButton4;
        default:
            return MouseButton::eUnknown;
    }
}

#endif

#if VNE_XWIN_HAS_WAYLAND
MouseButton mapLinuxEvdevButtonToMouse(std::uint32_t btn) {
    switch (btn) {
        case BTN_LEFT:
            return MouseButton::eLeft;
        case BTN_RIGHT:
            return MouseButton::eRight;
        case BTN_MIDDLE:
            return MouseButton::eMiddle;
        case BTN_SIDE:  // back
            return MouseButton::eButton3;
        case BTN_EXTRA:  // forward
            return MouseButton::eButton4;
        default:
            return MouseButton::eUnknown;
    }
}

#endif

}  // namespace

KeyCode mapNativeKeyToEventsDefault(WindowAPI api, uint64_t native_key_packed) noexcept {
    (void)native_key_packed;
    switch (api) {
        case WindowAPI::eNullWindow:
            return KeyCode::eUnknown;
#if VNE_XWIN_HAS_WIN32
        case WindowAPI::eWin32Window: {
            std::uintptr_t vk = 0;
            std::uintptr_t lp = 0;
            unpackWin32NativeKey(native_key_packed, &vk, &lp);
            return mapWin32Key(static_cast<WPARAM>(vk), static_cast<LPARAM>(lp));
        }
#endif
#if VNE_XWIN_HAS_COCOA
        case WindowAPI::eCocoaWindow:
            return mapCocoaKeyCode(static_cast<std::uint16_t>(native_key_packed & kLow16Mask));
#endif
#if VNE_XWIN_HAS_UIKIT
        case WindowAPI::eIosUikitWindow:
            return mapCocoaKeyCode(static_cast<std::uint16_t>(native_key_packed & kLow16Mask));
#endif
#if VNE_XWIN_HAS_X11
        case WindowAPI::eX11Window:
            return mapX11Keysym(static_cast<KeySym>(native_key_packed));
#endif
#if VNE_XWIN_HAS_WAYLAND
        case WindowAPI::eWaylandWindow:
            return mapWaylandKeysym(static_cast<std::uint32_t>(native_key_packed & kLow32Mask));
#endif
        default:
            return KeyCode::eUnknown;
    }
}

MouseButton mapNativeMouseToEventsDefault(WindowAPI api, uint64_t native_mouse_packed) noexcept {
#if VNE_XWIN_HAS_WIN32
    if (api == WindowAPI::eWin32Window) {
        unsigned int msg = 0;
        std::uintptr_t wp = 0;
        unpackWin32Mouse(native_mouse_packed, &msg, &wp);
        return mapWin32MouseButtonFromMessage(static_cast<UINT>(msg), static_cast<WPARAM>(wp));
    }
#endif
#if VNE_XWIN_HAS_COCOA
    if (api == WindowAPI::eCocoaWindow) {
        const auto bn = static_cast<std::uint32_t>(native_mouse_packed & kLowByteMask);
        if (bn <= kMouseButtonMask) {
            return static_cast<MouseButton>(bn);
        }
        return MouseButton::eUnknown;
    }
#endif
#if VNE_XWIN_HAS_UIKIT
    if (api == WindowAPI::eIosUikitWindow) {
        const auto bn = static_cast<std::uint32_t>(native_mouse_packed & kLowByteMask);
        if (bn <= kMouseButtonMask) {
            return static_cast<MouseButton>(bn);
        }
        return MouseButton::eUnknown;
    }
#endif
#if VNE_XWIN_HAS_X11
    if (api == WindowAPI::eX11Window) {
        return mapX11NativeButtonToMouse(static_cast<unsigned int>(native_mouse_packed & kLow32Mask));
    }
#endif
#if VNE_XWIN_HAS_WAYLAND
    if (api == WindowAPI::eWaylandWindow) {
        return mapLinuxEvdevButtonToMouse(static_cast<std::uint32_t>(native_mouse_packed & kLow32Mask));
    }
#endif
    (void)native_mouse_packed;
    (void)api;
    return MouseButton::eUnknown;
}

std::uint8_t mapNativeModifiersToEventsDefault(WindowAPI api, std::uint64_t native_modifiers_packed) noexcept {
#if VNE_XWIN_HAS_WIN32
    if (api == WindowAPI::eWin32Window) {
        return static_cast<std::uint8_t>(native_modifiers_packed & kLowByteMask);
    }
#endif
#if VNE_XWIN_HAS_COCOA
    if (api == WindowAPI::eCocoaWindow) {
        return mapCocoaModifiers(static_cast<unsigned long>(native_modifiers_packed));
    }
#endif
#if VNE_XWIN_HAS_UIKIT
    if (api == WindowAPI::eIosUikitWindow) {
        return mapCocoaModifiers(static_cast<unsigned long>(native_modifiers_packed));
    }
#endif
#if VNE_XWIN_HAS_X11
    if (api == WindowAPI::eX11Window) {
        return mapX11Modifiers(static_cast<unsigned int>(native_modifiers_packed));
    }
#endif
#if VNE_XWIN_HAS_WAYLAND
    if (api == WindowAPI::eWaylandWindow) {
        /* Wayland callers typically pass the byte from mapWaylandModifiers(...); custom hooks may pack differently. */
        return static_cast<std::uint8_t>(native_modifiers_packed & kLowByteMask);
    }
#endif
    (void)api;
    (void)native_modifiers_packed;
    return 0;
}

KeyCode mapNativeKeyToEvents(WindowAPI api, uint64_t native_key_packed, const WindowInputMapping* mapping) {
    if (mapping && mapping->native_key_to_events) {
        const KeyCode k = mapping->native_key_to_events(api, native_key_packed);
        if (k != KeyCode::eUnknown) {
            return k;
        }
    }
    return mapNativeKeyToEventsDefault(api, native_key_packed);
}

MouseButton mapNativeMouseToEvents(WindowAPI api, uint64_t native_mouse_packed, const WindowInputMapping* mapping) {
    if (mapping && mapping->native_mouse_to_events) {
        const MouseButton b = mapping->native_mouse_to_events(api, native_mouse_packed);
        if (b != MouseButton::eUnknown) {
            return b;
        }
    }
    return mapNativeMouseToEventsDefault(api, native_mouse_packed);
}

std::uint8_t mapNativeModifiersToEvents(WindowAPI api,
                                        std::uint64_t native_modifiers_packed,
                                        const WindowInputMapping* mapping) {
    if (mapping && mapping->native_modifiers_to_events) {
        return mapping->native_modifiers_to_events(api, native_modifiers_packed);
    }
    return mapNativeModifiersToEventsDefault(api, native_modifiers_packed);
}

}  // namespace vne::xwin
