#pragma once
/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   December 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

/** @file input_mapping_utils.h Packs native key and button values into the 64 bits WindowInputMapping receives.
 *
 * The layouts are public: they are listed at WindowInputMapping. Change both together.
 */

#include <cstdint>

namespace vne::xwin {

inline constexpr std::uint32_t kWin32ScanShift = 16U;
inline constexpr std::uint32_t kWin32ExtShift = 24U;
inline constexpr std::uint64_t kWin32VkMask = 0xFFFFULL;
inline constexpr std::uint64_t kWin32ScanMask = 0xFFULL;
inline constexpr std::uint64_t kWin32ExtMask = 0x1ULL;
inline constexpr std::uint64_t kWin32MsgMask = 0xFFFFFFFFULL;
inline constexpr std::uint32_t kWin32WParamShift = 32U;

/** @brief Win32 WM_KEY* message: low 16 = VK; bits 16-23 = scan; bit 24 = extended (from lParam). */
[[nodiscard]] inline uint64_t packWin32NativeKey(std::uintptr_t vk, std::uintptr_t l_param) noexcept {
    const auto scan =
        (static_cast<std::uint32_t>(l_param) >> kWin32ScanShift) & static_cast<std::uint32_t>(kWin32ScanMask);
    const auto ext = (static_cast<std::uint32_t>(l_param) & (1U << kWin32ExtShift)) != 0U ? 1U : 0U;
    uint64_t p = vk & kWin32VkMask;
    p |= (static_cast<uint64_t>(scan) << kWin32ScanShift);
    p |= (static_cast<uint64_t>(ext) << kWin32ExtShift);
    return p;
}

inline void unpackWin32NativeKey(uint64_t packed, std::uintptr_t* vk_out, std::uintptr_t* l_param_out) noexcept {
    *vk_out = static_cast<std::uint16_t>(packed & kWin32VkMask);
    const auto scan = static_cast<std::uint32_t>((packed >> kWin32ScanShift) & kWin32ScanMask);
    const auto ext = static_cast<std::uint32_t>((packed >> kWin32ExtShift) & kWin32ExtMask);
    std::uintptr_t lp = static_cast<std::uintptr_t>(scan) << kWin32ScanShift;
    if (ext != 0U) {
        lp |= static_cast<std::uintptr_t>(1U) << kWin32ExtShift;
    }
    *l_param_out = lp;
}

/** @brief Win32 mouse: low 32 = UINT msg, high 32 = WPARAM for XBUTTON. */
[[nodiscard]] inline uint64_t packWin32Mouse(unsigned int msg, std::uintptr_t w_param) noexcept {
    uint64_t p = static_cast<uint64_t>(msg) & kWin32MsgMask;
    p |= static_cast<uint64_t>(static_cast<std::uint32_t>(w_param)) << kWin32WParamShift;
    return p;
}

inline void unpackWin32Mouse(uint64_t packed, unsigned int* msg_out, std::uintptr_t* w_param_out) noexcept {
    *msg_out = static_cast<unsigned int>(packed & kWin32MsgMask);
    *w_param_out = static_cast<std::uint32_t>(packed >> kWin32WParamShift);
}

/** @brief Cocoa / UIKit NSEvent.keyCode (CGKeyCode). */
[[nodiscard]] inline uint64_t packCocoaNativeKey(std::uint16_t key_code) noexcept {
    return static_cast<uint64_t>(key_code);
}

/** @brief X11 KeySym or Wayland xkb_keysym_t (fits 32 bits). */
[[nodiscard]] inline uint64_t packXkbNativeKey(std::uint32_t keysym) noexcept {
    return static_cast<uint64_t>(keysym);
}

/** @brief Cocoa/UIKit NSEvent.buttonNumber (0-7 align with vne::events::MouseButton indices). */
[[nodiscard]] inline uint64_t packCocoaNativeMouse(std::uint16_t button_number) noexcept {
    return static_cast<uint64_t>(button_number);
}

/** @brief X11 ButtonPress/ButtonRelease button field (1-based button index). */
[[nodiscard]] inline uint64_t packX11NativeMouse(std::uint32_t x11_button) noexcept {
    return static_cast<uint64_t>(x11_button);
}

/** @brief Linux evdev button code (e.g. BTN_LEFT) as used by Wayland pointer protocol. */
[[nodiscard]] inline uint64_t packWaylandNativeMouse(std::uint32_t linux_input_button) noexcept {
    return static_cast<uint64_t>(linux_input_button);
}

}  // namespace vne::xwin
