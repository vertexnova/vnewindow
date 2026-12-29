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

/* The browser tables are plain C++, so they are tested on every platform. */

#include "platform/web/web_map_key.h"

#include <gtest/gtest.h>

#include <utility>

namespace vne::xwin {
namespace {

using vne::events::KeyCode;
using vne::events::MouseButton;

TEST(WebMapKeyTest, DomCodesMapToKeys) {
    const std::pair<const char*, KeyCode> cases[] = {
        {"KeyA", KeyCode::eA},
        {"KeyZ", KeyCode::eZ},
        {"Digit0", KeyCode::e0},
        {"Digit9", KeyCode::e9},
        {"Space", KeyCode::eSpace},
        {"Backquote", KeyCode::eGraveAccent},
        {"Enter", KeyCode::eEnter},
        {"NumpadEnter", KeyCode::eKpEnter},
        {"Escape", KeyCode::eEscape},
        {"ArrowUp", KeyCode::eUp},
        {"F1", KeyCode::eF1},
        {"F12", KeyCode::eF12},
        {"ShiftLeft", KeyCode::eLeftShift},
        {"ShiftRight", KeyCode::eRightShift},
        {"MetaLeft", KeyCode::eLeftSuper},
        {"Numpad0", KeyCode::eKp0},
        {"NumpadAdd", KeyCode::eKpAdd},
        {"keya", KeyCode::eUnknown},
        {"", KeyCode::eUnknown},
        {nullptr, KeyCode::eUnknown},
    };
    for (const auto& [code, key] : cases) {
        EXPECT_EQ(mapWebKey(code), key) << (code != nullptr ? code : "null");
    }
}

TEST(WebMapKeyTest, DomButtonsPutTheMiddleOneSecond) {
    EXPECT_EQ(mapWebMouseButton(0), MouseButton::eLeft);
    EXPECT_EQ(mapWebMouseButton(1), MouseButton::eMiddle);
    EXPECT_EQ(mapWebMouseButton(2), MouseButton::eRight);
    EXPECT_EQ(mapWebMouseButton(3), MouseButton::eButton3);
    EXPECT_EQ(mapWebMouseButton(4), MouseButton::eButton4);
    EXPECT_EQ(mapWebMouseButton(5), MouseButton::eUnknown);
}

TEST(WebMapKeyTest, ModifiersCombine) {
    EXPECT_EQ(mapWebModifiers(false, false, false, false), 0U);
    EXPECT_EQ(mapWebModifiers(true, false, true, false), vne::events::eModShift | vne::events::eModAlt);
    EXPECT_EQ(mapWebModifiers(false, true, false, true), vne::events::eModCtrl | vne::events::eModMeta);
}

}  // namespace
}  // namespace vne::xwin
