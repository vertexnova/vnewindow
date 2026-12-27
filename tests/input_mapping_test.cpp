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

/* Backend tables go through the public functions, so no window system or display is needed. */

#include "vertexnova/xwin/input_mapping.h"
#include "vertexnova/xwin/window_factory.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <vector>

namespace vne::xwin {
namespace {

using vne::events::KeyCode;
using vne::events::MouseButton;

/** Any backend will do for the hook tests; the null one has no table of its own. */
constexpr WindowAPI kNoTable = WindowAPI::eNullWindow;

struct KeyCase {
    uint64_t native;
    KeyCode expected;
};

struct ButtonCase {
    uint64_t native;
    MouseButton expected;
};

[[maybe_unused]] void expectKeys(WindowAPI api, const std::vector<KeyCase>& cases) {
    for (const KeyCase& key : cases) {
        EXPECT_EQ(mapNativeKeyToEvents(api, key.native), key.expected)
            << toString(api) << " native key 0x" << std::hex << key.native;
    }
}

[[maybe_unused]] void expectButtons(WindowAPI api, const std::vector<ButtonCase>& cases) {
    for (const ButtonCase& button : cases) {
        EXPECT_EQ(mapNativeMouseToEvents(api, button.native), button.expected)
            << toString(api) << " native button 0x" << std::hex << button.native;
    }
}

[[maybe_unused]] bool isBuilt(WindowAPI api) {
    const std::vector<WindowAPI> built = WindowFactory::getAvailableWindowAPIs();
    return std::find(built.begin(), built.end(), api) != built.end();
}

// ---------------------------------------------------------------------------
// Tokens
// ---------------------------------------------------------------------------

TEST(InputMappingTest, Win32KeyTokenRoundTrips) {
    constexpr std::uintptr_t kVk = 0x27;                              // VK_RIGHT
    constexpr std::uintptr_t kLParam = (0x4DU << 16U) | (1U << 24U);  // scan code + extended flag
    std::uintptr_t vk = 0;
    std::uintptr_t l_param = 0;
    unpackWin32NativeKey(packWin32NativeKey(kVk, kLParam), &vk, &l_param);
    EXPECT_EQ(vk, kVk);
    EXPECT_EQ(l_param, kLParam);
}

TEST(InputMappingTest, Win32MouseTokenKeepsMessageAndWParamApart) {
    constexpr unsigned int kXButtonDown = 0x020B;
    constexpr std::uintptr_t kWParam = 0x00020040U;
    unsigned int msg = 0;
    std::uintptr_t w_param = 0;
    unpackWin32Mouse(packWin32Mouse(kXButtonDown, kWParam), &msg, &w_param);
    EXPECT_EQ(msg, kXButtonDown);
    EXPECT_EQ(w_param, kWParam);
}

// ---------------------------------------------------------------------------
// Application hooks
// ---------------------------------------------------------------------------

TEST(InputMappingTest, HooksReceiveTheNativeValueAndDecide) {
    WindowInputMapping mapping;
    mapping.native_key_to_events = [](WindowAPI api, uint64_t native) {
        return api == kNoTable && native == 7U ? KeyCode::eF5 : KeyCode::eUnknown;
    };
    mapping.native_mouse_to_events = [](WindowAPI, uint64_t native) {
        return native == 8U ? MouseButton::eButton6 : MouseButton::eUnknown;
    };
    mapping.native_modifiers_to_events = [](WindowAPI, uint64_t native) { return static_cast<uint8_t>(native + 1U); };

    EXPECT_EQ(mapNativeKeyToEvents(kNoTable, 7U, &mapping), KeyCode::eF5);
    EXPECT_EQ(mapNativeMouseToEvents(kNoTable, 8U, &mapping), MouseButton::eButton6);
    EXPECT_EQ(mapNativeModifiersToEvents(kNoTable, 4U, &mapping), 5U);
}

TEST(InputMappingTest, EmptyHooksAreSkipped) {
    const WindowInputMapping mapping;
    EXPECT_EQ(mapNativeKeyToEvents(kNoTable, 1U, &mapping), KeyCode::eUnknown);
    EXPECT_EQ(mapNativeMouseToEvents(kNoTable, 1U, &mapping), MouseButton::eUnknown);
    EXPECT_EQ(mapNativeModifiersToEvents(kNoTable, 1U, &mapping), 0U);
}

// ---------------------------------------------------------------------------
// X11 and Wayland: the same keysyms, so the same answers
// ---------------------------------------------------------------------------

#if defined(__linux__) && !defined(__ANDROID__)

TEST(InputMappingTest, LinuxBackendsShareOneKeyTable) {
    const std::vector<KeyCase> cases = {
        {0x61, KeyCode::eA},  // a, z, A, Z
        {0x7A, KeyCode::eZ},
        {0x41, KeyCode::eA},
        {0x5A, KeyCode::eZ},
        {0x30, KeyCode::e0},
        {0x39, KeyCode::e9},
        {0x20, KeyCode::eSpace},
        {0x27, KeyCode::eApostrophe},
        {0x2C, KeyCode::eComma},
        {0x2D, KeyCode::eMinus},
        {0x2E, KeyCode::ePeriod},
        {0x2F, KeyCode::eSlash},
        {0x3B, KeyCode::eSemicolon},
        {0x3D, KeyCode::eEqual},
        {0x5B, KeyCode::eLeftBracket},
        {0x5C, KeyCode::eBackslash},
        {0x5D, KeyCode::eRightBracket},
        {0x60, KeyCode::eGraveAccent},
        {0xFF08, KeyCode::eBackspace},
        {0xFF09, KeyCode::eTab},
        {0xFF0A, KeyCode::eEnter},  // Linefeed
        {0xFF0D, KeyCode::eEnter},
        {0xFF13, KeyCode::ePause},
        {0xFF14, KeyCode::eScrollLock},
        {0xFF15, KeyCode::ePrintScreen},  // Sys_Req
        {0xFF1B, KeyCode::eEscape},
        {0xFF50, KeyCode::eHome},
        {0xFF51, KeyCode::eLeft},
        {0xFF52, KeyCode::eUp},
        {0xFF53, KeyCode::eRight},
        {0xFF54, KeyCode::eDown},
        {0xFF55, KeyCode::ePageUp},
        {0xFF56, KeyCode::ePageDown},
        {0xFF57, KeyCode::eEnd},
        {0xFF61, KeyCode::ePrintScreen},
        {0xFF63, KeyCode::eInsert},
        {0xFF67, KeyCode::eMenu},
        {0xFF7F, KeyCode::eNumLock},
        {0xFF8D, KeyCode::eKpEnter},
        {0xFFAA, KeyCode::eKpMultiply},
        {0xFFAB, KeyCode::eKpAdd},
        {0xFFAD, KeyCode::eKpSubtract},
        {0xFFAE, KeyCode::eKpDecimal},
        {0xFFAF, KeyCode::eKpDivide},
        {0xFFB0, KeyCode::eKp0},
        {0xFFB9, KeyCode::eKp9},
        {0xFFBD, KeyCode::eKpEqual},
        {0xFFBE, KeyCode::eF1},
        {0xFFC9, KeyCode::eF12},
        {0xFFD6, KeyCode::eF25},
        {0xFFE1, KeyCode::eLeftShift},
        {0xFFE2, KeyCode::eRightShift},
        {0xFFE3, KeyCode::eLeftControl},
        {0xFFE4, KeyCode::eRightControl},
        {0xFFE5, KeyCode::eCapsLock},
        {0xFFE7, KeyCode::eLeftAlt},  // Meta
        {0xFFE8, KeyCode::eRightAlt},
        {0xFFE9, KeyCode::eLeftAlt},
        {0xFFEA, KeyCode::eRightAlt},
        {0xFFEB, KeyCode::eLeftSuper},
        {0xFFEC, KeyCode::eRightSuper},
        {0xFFED, KeyCode::eLeftSuper},  // Hyper
        {0xFFEE, KeyCode::eRightSuper},
        {0xFFFF, KeyCode::eDelete},
        {0x00, KeyCode::eUnknown},
        {0xE9, KeyCode::eUnknown},        // eacute
        {0x1008FF11, KeyCode::eUnknown},  // volume down
    };
    for (const WindowAPI api : {WindowAPI::eX11Window, WindowAPI::eWaylandWindow}) {
        if (isBuilt(api)) {
            expectKeys(api, cases);
        }
    }
}

TEST(InputMappingTest, LinuxBackendsMapTheSameButtons) {
    if (isBuilt(WindowAPI::eX11Window)) {
        expectButtons(WindowAPI::eX11Window,
                      {{1, MouseButton::eLeft},
                       {2, MouseButton::eMiddle},
                       {3, MouseButton::eRight},
                       {8, MouseButton::eButton3},
                       {9, MouseButton::eButton4},
                       {0, MouseButton::eUnknown},
                       {4, MouseButton::eUnknown},  // a scroll step, not a button
                       {10, MouseButton::eUnknown}});
    }
    if (isBuilt(WindowAPI::eWaylandWindow)) {
        expectButtons(WindowAPI::eWaylandWindow,
                      {{0x110, MouseButton::eLeft},
                       {0x112, MouseButton::eMiddle},
                       {0x111, MouseButton::eRight},
                       {0x113, MouseButton::eButton3},    // BTN_SIDE, back
                       {0x114, MouseButton::eButton4},    // BTN_EXTRA, forward
                       {0x117, MouseButton::eUnknown}});  // BTN_TASK
    }
}

TEST(InputMappingTest, X11ModifiersIgnoreTheLockKeys) {
    if (!isBuilt(WindowAPI::eX11Window)) {
        GTEST_SKIP() << "built without the X11 backend";
    }
    const auto map = [](uint64_t state) { return mapNativeModifiersToEvents(WindowAPI::eX11Window, state); };
    EXPECT_EQ(map(0x01), vne::events::eModShift);
    EXPECT_EQ(map(0x04), vne::events::eModCtrl);
    EXPECT_EQ(map(0x08), vne::events::eModAlt);
    EXPECT_EQ(map(0x40), vne::events::eModSuper);
    EXPECT_EQ(map(0x02 | 0x10), 0U);  // CapsLock, NumLock
    EXPECT_EQ(map(0x05), vne::events::eModShift | vne::events::eModCtrl);
}

TEST(InputMappingTest, UnknownFromAHookFallsBackToTheBuiltInTable) {
    if (!isBuilt(WindowAPI::eX11Window)) {
        GTEST_SKIP() << "built without the X11 backend";
    }
    WindowInputMapping mapping;
    mapping.native_key_to_events = [](WindowAPI, uint64_t) { return KeyCode::eUnknown; };
    mapping.native_mouse_to_events = [](WindowAPI, uint64_t) { return MouseButton::eUnknown; };
    mapping.native_modifiers_to_events = [](WindowAPI, uint64_t) -> uint8_t { return 0U; };

    EXPECT_EQ(mapNativeKeyToEvents(WindowAPI::eX11Window, 0x61, &mapping), KeyCode::eA);
    EXPECT_EQ(mapNativeMouseToEvents(WindowAPI::eX11Window, 1U, &mapping), MouseButton::eLeft);
    EXPECT_EQ(mapNativeModifiersToEvents(WindowAPI::eX11Window, 0x01, &mapping), 0U) << "used as is";
}

#endif

// ---------------------------------------------------------------------------
// Win32
// ---------------------------------------------------------------------------

#if defined(_WIN32)

TEST(InputMappingTest, Win32KeyTable) {
    if (!isBuilt(WindowAPI::eWin32Window)) {
        GTEST_SKIP() << "built without the Win32 backend";
    }
    constexpr uint64_t kExtended = 1ULL << kWin32ExtShift;
    constexpr uint64_t kRightShiftScan = 0x36ULL << kWin32ScanShift;
    expectKeys(WindowAPI::eWin32Window,
               {{'A', KeyCode::eA},
                {'Z', KeyCode::eZ},
                {'0', KeyCode::e0},
                {'9', KeyCode::e9},
                {0x70, KeyCode::eF1},
                {0x87, KeyCode::eF24},
                {0x60, KeyCode::eKp0},
                {0x69, KeyCode::eKp9},
                {0x0D, KeyCode::eEnter},
                {0x0D | kExtended, KeyCode::eKpEnter},
                {0x1B, KeyCode::eEscape},
                {0x25, KeyCode::eLeft},
                {0x27, KeyCode::eRight},
                {0x10, KeyCode::eLeftShift},
                {0x10 | kRightShiftScan, KeyCode::eRightShift},
                {0x11, KeyCode::eLeftControl},
                {0x11 | kExtended, KeyCode::eRightControl},
                {0x12, KeyCode::eLeftAlt},
                {0x12 | kExtended, KeyCode::eRightAlt},
                {0x00, KeyCode::eUnknown}});
}

TEST(InputMappingTest, Win32ButtonTable) {
    if (!isBuilt(WindowAPI::eWin32Window)) {
        GTEST_SKIP() << "built without the Win32 backend";
    }
    expectButtons(WindowAPI::eWin32Window,
                  {{packWin32Mouse(0x0201, 0), MouseButton::eLeft},
                   {packWin32Mouse(0x0204, 0), MouseButton::eRight},
                   {packWin32Mouse(0x0207, 0), MouseButton::eMiddle},
                   {packWin32Mouse(0x020B, 0x00010000), MouseButton::eButton3},
                   {packWin32Mouse(0x020C, 0x00020000), MouseButton::eButton4},
                   {packWin32Mouse(0x020B, 0x00040000), MouseButton::eUnknown},  // no such X button
                   {packWin32Mouse(0x0200, 0), MouseButton::eUnknown}});         // WM_MOUSEMOVE
}

#endif

// ---------------------------------------------------------------------------
// Cocoa
// ---------------------------------------------------------------------------

#if defined(__APPLE__)

TEST(InputMappingTest, CocoaTables) {
    const WindowAPI api = isBuilt(WindowAPI::eCocoaWindow) ? WindowAPI::eCocoaWindow : WindowAPI::eIosUikitWindow;
    if (!isBuilt(api)) {
        GTEST_SKIP() << "built without the Cocoa or UIKit backend";
    }
    expectKeys(api,
               {{0x00, KeyCode::eA},
                {0x06, KeyCode::eZ},
                {0x1D, KeyCode::e0},
                {0x19, KeyCode::e9},
                {0x7A, KeyCode::eF1},
                {0x5A, KeyCode::eF20},
                {0x52, KeyCode::eKp0},
                {0x5C, KeyCode::eKp9},
                {0x24, KeyCode::eEnter},
                {0x4C, KeyCode::eKpEnter},
                {0x35, KeyCode::eEscape},
                {0x7B, KeyCode::eLeft},
                {0x7C, KeyCode::eRight},
                {0x38, KeyCode::eLeftShift},
                {0x3C, KeyCode::eRightShift},
                {0x37, KeyCode::eLeftSuper},
                {0x36, KeyCode::eRightSuper},
                {0xFFFF, KeyCode::eUnknown}});
    expectButtons(api,
                  {{0, MouseButton::eLeft},
                   {1, MouseButton::eRight},
                   {2, MouseButton::eMiddle},
                   {3, MouseButton::eButton3},
                   {8, MouseButton::eUnknown}});
    EXPECT_EQ(mapNativeModifiersToEvents(api, 1UL << 17U), vne::events::eModShift);
    EXPECT_EQ(mapNativeModifiersToEvents(api, 1UL << 18U), vne::events::eModCtrl);
    EXPECT_EQ(mapNativeModifiersToEvents(api, 1UL << 19U), vne::events::eModAlt);
    EXPECT_EQ(mapNativeModifiersToEvents(api, 1UL << 20U),
              vne::events::eModCmd | vne::events::eModMeta | vne::events::eModSuper);
}

#endif

}  // namespace
}  // namespace vne::xwin
