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

/* Real window messages, sent to our own hidden windows. SendMessage() calls the window procedure
 * directly; PostMessage() goes through WindowManager::processEvents() like user input does. */

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "common/event_recorder.h"
#include "common/native_backend.h"

#include <gtest/gtest.h>

#include <vector>

namespace vne::xwin::test {
namespace {

using vne::events::EventType;
using vne::events::KeyCode;
using vne::events::MouseButton;

constexpr LPARAM kExtendedKey = 1L << 24;

class Win32NativeWindowTest : public NativeBackendTest {
   protected:
    void SetUp() override {
        connect(WindowAPI::eWin32Window);
        if (IsSkipped() || HasFatalFailure()) {
            return;
        }
        window_ = manager_->openWindow(hiddenWindow());
        ASSERT_NE(window_, nullptr) << WindowFactory::getLastError();
        hwnd_ = static_cast<HWND>(window_->getNativeHandle().hwnd);
        manager_->processEvents();
        recorder_.clear();
    }

    EventRecorder recorder_;
    std::shared_ptr<Window> window_;
    HWND hwnd_ = nullptr;
};

TEST_F(Win32NativeWindowTest, CloseRequestReachesOnlyItsOwnWindow) {
    const auto second = manager_->openWindow(hiddenWindow());
    ASSERT_NE(second, nullptr);
    recorder_.clear();

    PostMessageW(static_cast<HWND>(second->getNativeHandle().hwnd), WM_CLOSE, 0, 0);
    manager_->processEvents();

    EXPECT_TRUE(window_->isOpen());
    EXPECT_FALSE(second->isOpen());
    EXPECT_NE(second->getNativeHandle().hwnd, nullptr) << "kept until the application destroys it";
    ASSERT_EQ(recorder_.types(), std::vector{EventType::eWindowClose});
    EXPECT_EQ(recorder_.events()[0].window_id, second->getId());
}

TEST_F(Win32NativeWindowTest, DestroyedNativeWindowClosesOurs) {
    DestroyWindow(hwnd_);

    EXPECT_FALSE(window_->isOpen());
    EXPECT_EQ(window_->getNativeHandle().hwnd, nullptr);
    EXPECT_EQ(recorder_.types(), std::vector{EventType::eWindowClose});
}

TEST_F(Win32NativeWindowTest, KeypadEnterIsNotTheMainEnter) {
    SendMessageW(hwnd_, WM_KEYDOWN, VK_RETURN, 0);
    SendMessageW(hwnd_, WM_KEYDOWN, VK_RETURN, kExtendedKey);

    // Two different keys, so the second one is a press and not a repeat.
    ASSERT_EQ(recorder_.types(), (std::vector{EventType::eKeyPressed, EventType::eKeyPressed}));
    EXPECT_EQ(recorder_.events()[0].key, KeyCode::eEnter);
    EXPECT_EQ(recorder_.events()[1].key, KeyCode::eKpEnter);
}

TEST_F(Win32NativeWindowTest, SurrogatePairBecomesOneText) {
    SendMessageW(hwnd_, WM_CHAR, 0xD83D, 0);
    SendMessageW(hwnd_, WM_CHAR, 0xDE00, 0);

    ASSERT_EQ(recorder_.types(), std::vector{EventType::eTextInput});
    EXPECT_EQ(recorder_.events()[0].text, "\xF0\x9F\x98\x80");
}

TEST_F(Win32NativeWindowTest, ButtonsCarryPositionAndUnknownOnesAreDropped) {
    const LPARAM position = MAKELPARAM(11, 22);
    SendMessageW(hwnd_, WM_RBUTTONDOWN, 0, position);
    SendMessageW(hwnd_, WM_RBUTTONUP, 0, position);
    SendMessageW(hwnd_, WM_XBUTTONDOWN, MAKEWPARAM(0, XBUTTON1), position);
    SendMessageW(hwnd_, WM_XBUTTONUP, MAKEWPARAM(0, XBUTTON1), position);
    SendMessageW(hwnd_, WM_XBUTTONDOWN, MAKEWPARAM(0, 4), position);
    SendMessageW(hwnd_, WM_XBUTTONUP, MAKEWPARAM(0, 4), position);

    ASSERT_EQ(recorder_.types(),
              (std::vector{EventType::eMouseButtonPressed,
                           EventType::eMouseButtonReleased,
                           EventType::eMouseButtonPressed,
                           EventType::eMouseButtonReleased}));
    const auto& events = recorder_.events();
    EXPECT_EQ(events[0].button, MouseButton::eRight);
    EXPECT_DOUBLE_EQ(events[0].x, 11.0);
    EXPECT_DOUBLE_EQ(events[0].y, 22.0);
    EXPECT_EQ(events[2].button, MouseButton::eButton3);
}

TEST_F(Win32NativeWindowTest, WheelUpAndLeftArePositive) {
    SendMessageW(hwnd_, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), 0);
    SendMessageW(hwnd_, WM_MOUSEHWHEEL, MAKEWPARAM(0, WHEEL_DELTA), 0);  // one notch to the right

    ASSERT_EQ(recorder_.types(), (std::vector{EventType::eMouseScrolled, EventType::eMouseScrolled}));
    EXPECT_DOUBLE_EQ(recorder_.events()[0].y_offset, 1.0);
    EXPECT_DOUBLE_EQ(recorder_.events()[1].x_offset, -1.0);
}

TEST_F(Win32NativeWindowTest, ResizeSetsTheClientArea) {
    window_->resize(320U, 200U);

    RECT client{};
    ASSERT_NE(GetClientRect(hwnd_, &client), 0);
    EXPECT_EQ(client.right, 320);
    EXPECT_EQ(client.bottom, 200);
    EXPECT_EQ(window_->getSize(), (WindowSize{320U, 200U}));
}

TEST_F(Win32NativeWindowTest, DisabledPointerCountsMovementPastTheEdges) {
    if (!isBackendRequired(WindowAPI::eWin32Window)) {
        GTEST_SKIP() << "moves and holds the real pointer; set VNE_XWIN_REQUIRE_BACKENDS=win32 to run it";
    }
    window_->setCursor(WindowCursor::eDisabled);
    SendMessageW(hwnd_, WM_SETFOCUS, 0, 0);
    recorder_.clear();

    SendMessageW(hwnd_, WM_MOUSEMOVE, 0, MAKELPARAM(2000, 1000));
    SendMessageW(hwnd_, WM_MOUSEMOVE, 0, MAKELPARAM(5000, 4000));
    SendMessageW(hwnd_, WM_MOUSEMOVE, 0, MAKELPARAM(-3000, -2000));

    const auto& events = recorder_.events();
    ASSERT_EQ(recorder_.types(), std::vector(3U, EventType::eMouseMoved));
    EXPECT_DOUBLE_EQ(events[1].x - events[0].x, 3000.0);
    EXPECT_DOUBLE_EQ(events[1].y - events[0].y, 3000.0);
    EXPECT_DOUBLE_EQ(events[2].x - events[1].x, -8000.0);
    EXPECT_DOUBLE_EQ(events[2].y - events[1].y, -6000.0);

    SendMessageW(hwnd_, WM_KILLFOCUS, 0, 0);
    recorder_.clear();
    SendMessageW(hwnd_, WM_MOUSEMOVE, 0, MAKELPARAM(7, 8));
    ASSERT_EQ(recorder_.events().size(), 1U);
    EXPECT_DOUBLE_EQ(recorder_.events()[0].x, 7.0);
    EXPECT_DOUBLE_EQ(recorder_.events()[0].y, 8.0);
}

TEST_F(Win32NativeWindowTest, FocusLossReleasesHeldKeys) {
    SendMessageW(hwnd_, WM_SETFOCUS, 0, 0);
    SendMessageW(hwnd_, WM_KEYDOWN, VK_RETURN, 0);
    SendMessageW(hwnd_, WM_KILLFOCUS, 0, 0);

    // The release goes out before the focus loss, so that it reaches the window that had the key.
    EXPECT_EQ(recorder_.types(),
              (std::vector{EventType::eWindowFocus,
                           EventType::eKeyPressed,
                           EventType::eKeyReleased,
                           EventType::eWindowFocus}));
}

TEST_F(Win32NativeWindowTest, UserClosedWindowIsDestroyedWhenRemoved) {
    PostMessageW(hwnd_, WM_CLOSE, 0, 0);
    manager_->processEvents();
    EXPECT_FALSE(window_->isOpen());
    EXPECT_TRUE(IsWindow(hwnd_) != FALSE) << "kept until the application removes it";

    manager_->removeWindow(window_);
    manager_->processEvents();

    EXPECT_TRUE(IsWindow(hwnd_) == FALSE);
}

}  // namespace
}  // namespace vne::xwin::test
