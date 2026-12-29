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

/* The bridge is built on every platform and only reports to the window, so the host's input path is tested here
 * with the null backend. What needs a real ANativeWindow (the reference held on the surface) needs a device. */

#include "vertexnova/xwin/android/android_bridge.h"

#include "common/null_backend.h"

#include <gtest/gtest.h>

#include <vector>

namespace vne::xwin::test {
namespace {

using vne::events::EventType;
using vne::events::KeyCode;
namespace bridge = vne::xwin::android_bridge;
using Types = std::vector<EventType>;

class AndroidBridgeTest : public NullBackendTest {
   protected:
    void SetUp() override {
        ASSERT_NO_FATAL_FAILURE(NullBackendTest::SetUp());
        window_ = manager_->openWindow("android", 100U, 50U);
        ASSERT_NE(window_, nullptr);
        recorder_.clear();
    }

    std::shared_ptr<Window> window_;
};

TEST_F(AndroidBridgeTest, TouchPhasesAreForwardedWithTheirFinger) {
    bridge::injectTouch(*window_, 7U, 10.0, 20.0, TouchPhase::eDown);
    bridge::injectTouch(*window_, 7U, 12.0, 22.0, TouchPhase::eMove);
    bridge::injectTouch(*window_, 7U, 12.0, 22.0, TouchPhase::eUp);

    ASSERT_EQ(recorder_.types(), (Types{EventType::eTouchPress, EventType::eTouchMove, EventType::eTouchRelease}));
    EXPECT_EQ(recorder_.events()[0].touch_id, 7U);
    EXPECT_DOUBLE_EQ(recorder_.events()[1].x, 12.0);
    EXPECT_DOUBLE_EQ(recorder_.events()[1].y, 22.0);
}

TEST_F(AndroidBridgeTest, SecondPressOfAHeldKeyIsARepeat) {
    bridge::injectKey(*window_, KeyCode::eA, true);
    bridge::injectKey(*window_, KeyCode::eA, true);
    bridge::injectKey(*window_, KeyCode::eA, false);

    EXPECT_EQ(recorder_.types(), (Types{EventType::eKeyPressed, EventType::eKeyRepeat, EventType::eKeyReleased}));
}

TEST_F(AndroidBridgeTest, TextIsUtf8AndControlCharactersAreDropped) {
    bridge::injectText(*window_, "caf\xC3\xA9");
    bridge::injectText(*window_, "\n");
    bridge::injectText(*window_, nullptr);

    ASSERT_EQ(recorder_.types(), Types{EventType::eTextInput});
    EXPECT_EQ(recorder_.events()[0].text, "caf\xC3\xA9");
}

TEST_F(AndroidBridgeTest, ResizeIsReportedOnceAndInPixels) {
    bridge::injectResize(*window_, 1080U, 1920U);
    bridge::injectResize(*window_, 1080U, 1920U);

    EXPECT_EQ(window_->getSize(), (WindowSize{1080U, 1920U}));
    EXPECT_EQ(window_->getFramebufferSize(), (WindowSize{1080U, 1920U}));
    EXPECT_EQ(recorder_.types(), Types{EventType::eWindowResize});
}

TEST_F(AndroidBridgeTest, DensitySafeAreaAndFocusAreForwardedWhenTheyChange) {
    bridge::injectDpiScale(*window_, 2.625F);
    bridge::injectDpiScale(*window_, 2.625F);
    bridge::injectDpiScale(*window_, 0.0F);  // not a density
    bridge::injectSafeArea(*window_, 24.0F, 0.0F, 48.0F, 0.0F);
    bridge::injectSafeArea(*window_, 24.0F, 0.0F, 48.0F, 0.0F);
    bridge::injectFocus(*window_, true);
    bridge::injectFocus(*window_, true);

    ASSERT_EQ(recorder_.types(),
              (Types{EventType::eWindowDpiChanged, EventType::eWindowSafeAreaChanged, EventType::eWindowFocus}));
    EXPECT_FLOAT_EQ(recorder_.events()[0].scale, 2.625F);
    EXPECT_FLOAT_EQ(recorder_.events()[1].insets[0], 24.0F);
    EXPECT_FLOAT_EQ(recorder_.events()[1].insets[2], 48.0F);
    EXPECT_TRUE(window_->isFocused());
}

TEST_F(AndroidBridgeTest, LosingFocusReleasesAKeyThatIsStillDown) {
    bridge::injectFocus(*window_, true);
    bridge::injectKey(*window_, KeyCode::eA, true);

    bridge::injectFocus(*window_, false);

    EXPECT_EQ(
        recorder_.types(),
        (Types{EventType::eWindowFocus, EventType::eKeyPressed, EventType::eKeyReleased, EventType::eWindowFocus}));
}

// The host keeps forwarding callbacks until the activity says the surface is gone, which can be after the window.
TEST_F(AndroidBridgeTest, CallbacksAfterTheWindowIsRemovedAreIgnored) {
    manager_->removeWindow(window_);
    manager_->processEvents();
    recorder_.clear();

    bridge::injectTouch(*window_, 1U, 1.0, 2.0, TouchPhase::eDown);
    bridge::injectKey(*window_, KeyCode::eA, true);
    bridge::injectText(*window_, "x");
    bridge::injectResize(*window_, 10U, 10U);
    bridge::injectFocus(*window_, true);
    bridge::injectDpiScale(*window_, 3.0F);
    bridge::injectSafeArea(*window_, 1.0F, 1.0F, 1.0F, 1.0F);

    EXPECT_TRUE(recorder_.events().empty());
    EXPECT_NE(window_->getSize(), (WindowSize{10U, 10U}));
}

TEST_F(AndroidBridgeTest, CallbacksAfterTheManagerIsGoneAreIgnored) {
    manager_.reset();
    recorder_.clear();

    bridge::injectTouch(*window_, 1U, 1.0, 2.0, TouchPhase::eDown);
    bridge::injectResize(*window_, 10U, 10U);
    bridge::injectFocus(*window_, true);

    EXPECT_TRUE(recorder_.events().empty());
    EXPECT_FALSE(window_->isOpen());
}

}  // namespace
}  // namespace vne::xwin::test
