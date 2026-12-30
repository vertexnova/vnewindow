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

/* The functions are built on every platform and only report to the window, so the host's input path is tested here
 * with the null backend. What needs a real ANativeWindow (the reference held on the surface) needs a device. */

#include "vertexnova/xwin/window_host.h"

#include "common/null_backend.h"

#include <gtest/gtest.h>

#include <vector>

namespace vne::xwin::test {
namespace {

using vne::events::EventType;
using vne::events::KeyCode;
using Types = std::vector<EventType>;

class WindowHostTest : public NullBackendTest {
   protected:
    void SetUp() override {
        ASSERT_NO_FATAL_FAILURE(NullBackendTest::SetUp());
        window_ = manager_->openWindow("host", 100U, 50U);
        ASSERT_NE(window_, nullptr);
        recorder_.clear();
    }

    std::shared_ptr<Window> window_;
};

TEST_F(WindowHostTest, TouchPhasesAreForwardedWithTheirFinger) {
    host::notifyTouch(*window_, 7U, 10.0, 20.0, TouchPhase::eDown);
    host::notifyTouch(*window_, 7U, 12.0, 22.0, TouchPhase::eMove);
    host::notifyTouch(*window_, 7U, 12.0, 22.0, TouchPhase::eUp);

    ASSERT_EQ(recorder_.types(), (Types{EventType::eTouchPress, EventType::eTouchMove, EventType::eTouchRelease}));
    EXPECT_EQ(recorder_.events()[0].touch_id, 7U);
    EXPECT_DOUBLE_EQ(recorder_.events()[1].x, 12.0);
    EXPECT_DOUBLE_EQ(recorder_.events()[1].y, 22.0);
}

TEST_F(WindowHostTest, SecondPressOfAHeldKeyIsARepeat) {
    host::notifyKey(*window_, KeyCode::eA, true);
    host::notifyKey(*window_, KeyCode::eA, true);
    host::notifyKey(*window_, KeyCode::eA, false);

    EXPECT_EQ(recorder_.types(), (Types{EventType::eKeyPressed, EventType::eKeyRepeat, EventType::eKeyReleased}));
}

TEST_F(WindowHostTest, TextIsUtf8AndControlCharactersAreDropped) {
    host::notifyText(*window_, "caf\xC3\xA9");
    host::notifyText(*window_, "\n");
    host::notifyText(*window_, nullptr);

    ASSERT_EQ(recorder_.types(), Types{EventType::eTextInput});
    EXPECT_EQ(recorder_.events()[0].text, "caf\xC3\xA9");
}

TEST_F(WindowHostTest, ResizeIsReportedOnceAndInPixels) {
    host::notifyResize(*window_, 1080U, 1920U);
    host::notifyResize(*window_, 1080U, 1920U);

    EXPECT_EQ(window_->getSize(), (WindowSize{1080U, 1920U}));
    EXPECT_EQ(window_->getFramebufferSize(), (WindowSize{1080U, 1920U}));
    EXPECT_EQ(recorder_.types(), Types{EventType::eWindowResize});
}

TEST_F(WindowHostTest, DensitySafeAreaAndFocusAreForwardedWhenTheyChange) {
    host::notifyDpiScale(*window_, 2.625F);
    host::notifyDpiScale(*window_, 2.625F);
    host::notifyDpiScale(*window_, 0.0F);  // not a density
    host::notifySafeArea(*window_, 24.0F, 0.0F, 48.0F, 0.0F);
    host::notifySafeArea(*window_, 24.0F, 0.0F, 48.0F, 0.0F);
    host::notifyFocus(*window_, true);
    host::notifyFocus(*window_, true);

    ASSERT_EQ(recorder_.types(),
              (Types{EventType::eWindowDpiChanged, EventType::eWindowSafeAreaChanged, EventType::eWindowFocus}));
    EXPECT_FLOAT_EQ(recorder_.events()[0].scale, 2.625F);
    EXPECT_FLOAT_EQ(recorder_.events()[1].insets[0], 24.0F);
    EXPECT_FLOAT_EQ(recorder_.events()[1].insets[2], 48.0F);
    EXPECT_TRUE(window_->isFocused());
}

TEST_F(WindowHostTest, LosingFocusReleasesAKeyThatIsStillDown) {
    host::notifyFocus(*window_, true);
    host::notifyKey(*window_, KeyCode::eA, true);

    host::notifyFocus(*window_, false);

    EXPECT_EQ(
        recorder_.types(),
        (Types{EventType::eWindowFocus, EventType::eKeyPressed, EventType::eKeyReleased, EventType::eWindowFocus}));
}

// The host keeps forwarding callbacks until the activity says the surface is gone, which can be after the window.
TEST_F(WindowHostTest, CallbacksAfterTheWindowIsRemovedAreIgnored) {
    manager_->removeWindow(window_);
    manager_->processEvents();
    recorder_.clear();

    host::notifyTouch(*window_, 1U, 1.0, 2.0, TouchPhase::eDown);
    host::notifyKey(*window_, KeyCode::eA, true);
    host::notifyText(*window_, "x");
    host::notifyResize(*window_, 10U, 10U);
    host::notifyFocus(*window_, true);
    host::notifyDpiScale(*window_, 3.0F);
    host::notifySafeArea(*window_, 1.0F, 1.0F, 1.0F, 1.0F);

    EXPECT_TRUE(recorder_.events().empty());
    EXPECT_NE(window_->getSize(), (WindowSize{10U, 10U}));
}

TEST_F(WindowHostTest, CallbacksAfterTheManagerIsGoneAreIgnored) {
    manager_.reset();
    recorder_.clear();

    host::notifyTouch(*window_, 1U, 1.0, 2.0, TouchPhase::eDown);
    host::notifyResize(*window_, 10U, 10U);
    host::notifyFocus(*window_, true);

    EXPECT_TRUE(recorder_.events().empty());
    EXPECT_FALSE(window_->isOpen());
}

#if !defined(__EMSCRIPTEN__)
TEST(WindowHostCanvasTest, TheCanvasIsNeverTransferredOffTheWeb) {
    host::markCanvasControlTransferred();
    EXPECT_FALSE(host::canvasControlTransferred());
}
#endif

}  // namespace
}  // namespace vne::xwin::test
