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

#include "vertexnova/xwin/input_mapping.h"

#include <gtest/gtest.h>

namespace {

TEST(InputMappingTest, Win32KeyTokenRoundTrips) {
    constexpr std::uintptr_t kVk = 0x27;                              // VK_RIGHT
    constexpr std::uintptr_t kLParam = (0x4DU << 16U) | (1U << 24U);  // scan code + extended flag
    std::uintptr_t vk = 0;
    std::uintptr_t l_param = 0;
    vne::xwin::unpackWin32NativeKey(vne::xwin::packWin32NativeKey(kVk, kLParam), &vk, &l_param);
    EXPECT_EQ(vk, kVk);
    EXPECT_EQ(l_param, kLParam);
}

TEST(InputMappingTest, Win32MouseTokenKeepsMessageAndWParamApart) {
    constexpr unsigned int kXButtonDown = 0x020B;
    constexpr std::uintptr_t kWParam = 0x00020040U;
    unsigned int msg = 0;
    std::uintptr_t w_param = 0;
    vne::xwin::unpackWin32Mouse(vne::xwin::packWin32Mouse(kXButtonDown, kWParam), &msg, &w_param);
    EXPECT_EQ(msg, kXButtonDown);
    EXPECT_EQ(w_param, kWParam);
}

}  // namespace
