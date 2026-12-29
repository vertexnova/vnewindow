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

/* Runs in a browser. The tests dispatch DOM events, which reach the backend synchronously. */

#include "common/event_recorder.h"
#include "common/native_backend.h"

#include <gtest/gtest.h>

#include <emscripten/emscripten.h>

#include <vector>

namespace vne::xwin::test {
namespace {

using vne::events::EventType;

class WebNativeWindowTest : public NativeBackendTest {
   protected:
    void SetUp() override {
        connect(WindowAPI::eWebWindow);
        if (IsSkipped() || HasFatalFailure()) {
            return;
        }
        window_ = manager_->openWindow("vnexwin-test", 200U, 100U);
        ASSERT_NE(window_, nullptr) << WindowFactory::getLastError();
        recorder_.clear();
    }

    EventRecorder recorder_;
    std::shared_ptr<Window> window_;
};

TEST_F(WebNativeWindowTest, KeysReachTheFocusedWindow) {
    EXPECT_TRUE(window_->isFocused());
    // clang-format off
    EM_ASM({
        window.dispatchEvent(new KeyboardEvent('keydown', { code: 'KeyA', shiftKey: true }));
        window.dispatchEvent(new KeyboardEvent('keyup', { code: 'KeyA' }));
    });
    // clang-format on

    ASSERT_EQ(recorder_.types(), (std::vector{EventType::eKeyPressed, EventType::eKeyReleased}));
    EXPECT_EQ(recorder_.events()[0].key, vne::events::KeyCode::eA);
    EXPECT_EQ(recorder_.events()[0].modifiers, vne::events::eModShift);
}

TEST_F(WebNativeWindowTest, ButtonsCarryThePositionInsideTheCanvas) {
    // clang-format off
    EM_ASM({
        var canvas = document.querySelector('#canvas');
        var box = canvas.getBoundingClientRect();
        var at = ({ button: 2, clientX: Math.floor(box.left) + 11, clientY: Math.floor(box.top) + 22 });
        canvas.dispatchEvent(new MouseEvent('mousedown', at));
        canvas.dispatchEvent(new MouseEvent('mouseup', at));
    });
    // clang-format on

    ASSERT_EQ(recorder_.types(), (std::vector{EventType::eMouseButtonPressed, EventType::eMouseButtonReleased}));
    EXPECT_EQ(recorder_.events()[0].button, vne::events::MouseButton::eRight);
    EXPECT_NEAR(recorder_.events()[0].x, 11.0, 1.0);
    EXPECT_NEAR(recorder_.events()[0].y, 22.0, 1.0);
}

TEST_F(WebNativeWindowTest, LockedPointerCountsMovementPastTheEdges) {
    window_->setCursor(WindowCursor::eDisabled);
    // The browser locks the pointer only after a click by the user, so the page pretends it did.
    // clang-format off
    EM_ASM({
        var canvas = document.querySelector('#canvas');
        Object.defineProperty(document, 'pointerLockElement', ({ configurable: true, get: function() { return canvas; } }));
        canvas.dispatchEvent(new MouseEvent('mousemove', { movementX: 900, movementY: 700 }));
        canvas.dispatchEvent(new MouseEvent('mousemove', { movementX: -5000, movementY: -4000 }));
        delete document.pointerLockElement;
        var box = canvas.getBoundingClientRect();
        canvas.dispatchEvent(new MouseEvent('mousemove', { clientX: Math.floor(box.left) + 11, clientY: Math.floor(box.top) + 22 }));
    });
// clang-format on

ASSERT_EQ(recorder_.types(), std::vector(3U, EventType::eMouseMoved));
const auto& events = recorder_.events();
EXPECT_GE(events[0].x, 900.0);
EXPECT_GE(events[0].y, 700.0);
EXPECT_DOUBLE_EQ(events[1].x, events[0].x - 5000.0);
EXPECT_DOUBLE_EQ(events[1].y, events[0].y - 4000.0);
EXPECT_NEAR(events[2].x, 11.0, 1.0);
EXPECT_NEAR(events[2].y, 22.0, 1.0);
}

TEST_F(WebNativeWindowTest, WheelAfterTheBrowserFreedThePointerCarriesItsPosition) {
    window_->setCursor(WindowCursor::eDisabled);
    // clang-format off
    EM_ASM({
        var canvas = document.querySelector('#canvas');
        Object.defineProperty(document, 'pointerLockElement', ({ configurable: true, get: function() { return canvas; } }));
        canvas.dispatchEvent(new MouseEvent('mousemove', { movementX: 900, movementY: 700 }));
        delete document.pointerLockElement;
        var box = canvas.getBoundingClientRect();
        canvas.dispatchEvent(new WheelEvent('wheel', { deltaY: -100, clientX: Math.floor(box.left) + 11, clientY: Math.floor(box.top) + 22 }));
    });
// clang-format on

ASSERT_EQ(recorder_.types(), (std::vector{EventType::eMouseMoved, EventType::eMouseScrolled}));
EXPECT_NEAR(recorder_.events()[1].x, 11.0, 1.0);
EXPECT_NEAR(recorder_.events()[1].y, 22.0, 1.0);
}

TEST_F(WebNativeWindowTest, WheelUpIsPositiveInNotches) {
    // clang-format off
    EM_ASM({
        var canvas = document.querySelector('#canvas');
        canvas.dispatchEvent(new WheelEvent('wheel', { deltaY: -100, deltaMode: 0 }));
        canvas.dispatchEvent(new WheelEvent('wheel', { deltaY: 3, deltaMode: 1 }));
    });
    // clang-format on

    ASSERT_EQ(recorder_.types(), (std::vector{EventType::eMouseScrolled, EventType::eMouseScrolled}));
    EXPECT_DOUBLE_EQ(recorder_.events()[0].y_offset, 1.0);
    EXPECT_DOUBLE_EQ(recorder_.events()[1].y_offset, -1.0);
}

TEST_F(WebNativeWindowTest, ClosedWindowNoLongerListens) {
    window_->close();
    recorder_.clear();
    // clang-format off
    EM_ASM({
        window.dispatchEvent(new KeyboardEvent('keydown', { code: 'KeyA' }));
        document.querySelector('#canvas').dispatchEvent(new MouseEvent('mousedown', { button: 0 }));
    });
    // clang-format on

    EXPECT_TRUE(recorder_.events().empty());
}

}  // namespace
}  // namespace vne::xwin::test
