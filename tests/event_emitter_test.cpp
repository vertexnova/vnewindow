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

/* One call in, one vne::events event out with the right payload, plus the Input mirror. */

#include "vertexnova/xwin/event_emitter.h"
#include "vertexnova/xwin/window_descriptor.h"

#include "common/event_recorder.h"

#include <gtest/gtest.h>

#include <array>
#include <vector>

namespace vne::xwin::test {
namespace {

using vne::events::EventType;
using vne::events::Input;
using vne::events::KeyCode;
using vne::events::MouseButton;
using Types = std::vector<EventType>;

class EventEmitterTest : public ::testing::Test {
   protected:
    static constexpr vne::events::WindowId kWindowId = 7U;

    WindowDescriptor descriptor_;
    EventRecorder recorder_;
    EventEmitter emitter_{kWindowId, descriptor_};
};

TEST_F(EventEmitterTest, StampsTheOwningWindowIdOnEveryEvent) {
    emitter_.keyDown(KeyCode::eA, 0, false);
    emitter_.textInput("a");
    emitter_.mouseMove(1.0, 2.0, 0);
    emitter_.touch(1U, 3.0, 4.0, TouchPhase::eDown, 0);
    emitter_.windowResize(800U, 600U);
    emitter_.windowClose();

    ASSERT_EQ(recorder_.events().size(), 6U);
    for (const RecordedEvent& event : recorder_.events()) {
        EXPECT_EQ(event.window_id, kWindowId);
    }
}

// ---------------------------------------------------------------------------
// Descriptor flags - the only place enable_events / enable_input are consulted
// ---------------------------------------------------------------------------

TEST_F(EventEmitterTest, DisabledEventsQueueNothingButKeepTheInputMirror) {
    descriptor_.enable_events = false;

    emitter_.keyDown(KeyCode::eB, 0, false);
    emitter_.keyDown(KeyCode::eC, 0, false);
    emitter_.keyUp(KeyCode::eC, 0);
    emitter_.textInput("b");
    emitter_.mouseButton(MouseButton::eLeft, true, 1.0, 2.0, 0);
    emitter_.mouseMove(3.0, 4.0, 0);
    emitter_.mouseScroll(0.0F, 1.0F, 3.0, 4.0, 0);
    emitter_.touch(1U, 1.0, 2.0, TouchPhase::eDown, 0);
    emitter_.windowResize(5U, 6U);
    emitter_.windowClose();
    emitter_.windowFocus(true);
    emitter_.windowMinimize();
    emitter_.windowRestore();
    emitter_.windowMove(1, 2);
    emitter_.windowDpiChanged(2.0F);
    emitter_.windowSafeAreaChanged(1.0F, 1.0F, 1.0F, 1.0F);

    EXPECT_TRUE(recorder_.events().empty());
    EXPECT_TRUE(Input::isKeyPressed(static_cast<int>(KeyCode::eB)));
    EXPECT_FALSE(Input::isKeyPressed(static_cast<int>(KeyCode::eC)));
    EXPECT_TRUE(Input::isMouseButtonPressed(static_cast<int>(MouseButton::eLeft)));
    EXPECT_EQ(Input::mousePosition(), (std::pair{3, 4}));
    EXPECT_EQ(Input::windowSize(), (std::pair{5, 6}));
}

TEST_F(EventEmitterTest, DisabledInputKeepsEventsButNoMirror) {
    descriptor_.enable_input = false;

    emitter_.keyDown(KeyCode::eC, 0, false);
    emitter_.mouseButton(MouseButton::eLeft, true, 1.0, 2.0, 0);
    emitter_.mouseMove(3.0, 4.0, 0);
    emitter_.windowResize(5U, 6U);

    EXPECT_EQ(recorder_.events().size(), 4U);
    EXPECT_FALSE(Input::isKeyPressed(static_cast<int>(KeyCode::eC)));
    EXPECT_FALSE(Input::isMouseButtonPressed(static_cast<int>(MouseButton::eLeft)));
    EXPECT_EQ(Input::mousePosition(), (std::pair{0, 0}));
    EXPECT_EQ(Input::windowSize(), (std::pair{0, 0}));
}

// ---------------------------------------------------------------------------
// Keyboard and text
// ---------------------------------------------------------------------------

TEST_F(EventEmitterTest, KeyEventsCarryKeyAndModifiers) {
    emitter_.keyDown(KeyCode::eD, vne::events::eModShift, false);
    emitter_.keyDown(KeyCode::eD, vne::events::eModShift, true);
    emitter_.keyUp(KeyCode::eD, vne::events::eModShift);

    EXPECT_EQ(recorder_.types(), (Types{EventType::eKeyPressed, EventType::eKeyRepeat, EventType::eKeyReleased}));
    for (const RecordedEvent& event : recorder_.events()) {
        EXPECT_EQ(event.key, KeyCode::eD);
        EXPECT_EQ(event.modifiers, vne::events::eModShift);
    }
}

TEST_F(EventEmitterTest, UnknownKeysAndButtonsAreDropped) {
    emitter_.keyDown(KeyCode::eUnknown, 0, false);
    emitter_.keyUp(KeyCode::eUnknown, 0);
    emitter_.mouseButton(MouseButton::eUnknown, true, 1.0, 2.0, 0);

    EXPECT_TRUE(recorder_.events().empty());
}

TEST_F(EventEmitterTest, TextInputCarriesUtf8AndDropsEmpty) {
    emitter_.textInput(nullptr);
    emitter_.textInput("");
    EXPECT_TRUE(recorder_.events().empty());

    emitter_.textInput("\xE3\x81\x82");
    ASSERT_EQ(recorder_.types(), Types{EventType::eTextInput});
    EXPECT_EQ(recorder_.events()[0].text, "\xE3\x81\x82");
}

// ---------------------------------------------------------------------------
// Pointer and touch
// ---------------------------------------------------------------------------

TEST_F(EventEmitterTest, MouseButtonsCarryPositionAndMirrorIntoInput) {
    emitter_.mouseButton(MouseButton::eRight, true, 5.0, 6.0, vne::events::eModAlt);
    EXPECT_TRUE(Input::isMouseButtonPressed(static_cast<int>(MouseButton::eRight)));
    emitter_.mouseButton(MouseButton::eRight, false, 7.0, 8.0, 0);
    EXPECT_FALSE(Input::isMouseButtonPressed(static_cast<int>(MouseButton::eRight)));

    ASSERT_EQ(recorder_.types(), (Types{EventType::eMouseButtonPressed, EventType::eMouseButtonReleased}));
    const auto& events = recorder_.events();
    EXPECT_EQ(events[0].button, MouseButton::eRight);
    EXPECT_EQ(events[0].modifiers, vne::events::eModAlt);
    EXPECT_DOUBLE_EQ(events[0].x, 5.0);
    EXPECT_DOUBLE_EQ(events[0].y, 6.0);
    EXPECT_DOUBLE_EQ(events[1].x, 7.0);
    EXPECT_DOUBLE_EQ(events[1].y, 8.0);
}

TEST_F(EventEmitterTest, MouseMoveKeepsSubPixelPositions) {
    emitter_.mouseMove(10.25, 20.75, vne::events::eModCtrl);

    ASSERT_EQ(recorder_.types(), Types{EventType::eMouseMoved});
    EXPECT_DOUBLE_EQ(recorder_.events()[0].x, 10.25);
    EXPECT_DOUBLE_EQ(recorder_.events()[0].y, 20.75);
    EXPECT_EQ(recorder_.events()[0].modifiers, vne::events::eModCtrl);
    EXPECT_EQ(Input::mousePosition(), (std::pair{10, 20}));
}

TEST_F(EventEmitterTest, ScrollCarriesOffsetsAndCursorPosition) {
    emitter_.mouseScroll(-1.0F, 0.5F, 320.0, 240.0, vne::events::eModCtrl);

    ASSERT_EQ(recorder_.types(), Types{EventType::eMouseScrolled});
    const RecordedEvent& event = recorder_.events()[0];
    EXPECT_DOUBLE_EQ(event.x_offset, -1.0);
    EXPECT_DOUBLE_EQ(event.y_offset, 0.5);
    EXPECT_DOUBLE_EQ(event.x, 320.0);
    EXPECT_DOUBLE_EQ(event.y, 240.0);
    EXPECT_EQ(event.modifiers, vne::events::eModCtrl);
}

TEST_F(EventEmitterTest, TouchPhasesMapToDistinctEvents) {
    emitter_.touch(7U, 1.0, 2.0, TouchPhase::eDown, 0);
    emitter_.touch(7U, 3.0, 4.0, TouchPhase::eMove, 0);
    emitter_.touch(7U, 5.0, 6.0, TouchPhase::eUp, 0);

    ASSERT_EQ(recorder_.types(), (Types{EventType::eTouchPress, EventType::eTouchMove, EventType::eTouchRelease}));
    double expected = 1.0;
    for (const RecordedEvent& event : recorder_.events()) {
        EXPECT_EQ(event.touch_id, 7U);
        EXPECT_DOUBLE_EQ(event.x, expected);
        EXPECT_DOUBLE_EQ(event.y, expected + 1.0);
        expected += 2.0;
    }
}

// ---------------------------------------------------------------------------
// Window state
// ---------------------------------------------------------------------------

TEST_F(EventEmitterTest, WindowStateEventsCarryTheirValues) {
    emitter_.windowResize(1024U, 768U);
    emitter_.windowFocus(true);
    emitter_.windowFocus(false);
    emitter_.windowMinimize();
    emitter_.windowRestore();
    emitter_.windowMove(-10, 20);
    emitter_.windowDpiChanged(1.5F);
    emitter_.windowSafeAreaChanged(59.0F, 1.0F, 34.0F, 2.0F);
    emitter_.windowClose();

    const Types expected = {EventType::eWindowResize,
                            EventType::eWindowFocus,
                            EventType::eWindowFocus,
                            EventType::eWindowMinimize,
                            EventType::eWindowRestore,
                            EventType::eWindowMove,
                            EventType::eWindowDpiChanged,
                            EventType::eWindowSafeAreaChanged,
                            EventType::eWindowClose};
    ASSERT_EQ(recorder_.types(), expected);
    const auto& events = recorder_.events();
    EXPECT_EQ(events[0].width, 1024U);
    EXPECT_EQ(events[0].height, 768U);
    EXPECT_TRUE(events[1].focused);
    EXPECT_FALSE(events[2].focused);
    EXPECT_DOUBLE_EQ(events[5].x, -10.0);
    EXPECT_DOUBLE_EQ(events[5].y, 20.0);
    EXPECT_FLOAT_EQ(events[6].scale, 1.5F);
    EXPECT_EQ(events[7].insets, (std::array{59.0F, 1.0F, 34.0F, 2.0F}));
    EXPECT_EQ(Input::windowSize(), (std::pair{1024, 768}));
}

TEST_F(EventEmitterTest, ApplicationLifecycleCarriesNoWindowId) {
    EventEmitter::applicationLifecycle(ApplicationLifecycle::ePause);
    EventEmitter::applicationLifecycle(ApplicationLifecycle::eResume);
    EventEmitter::applicationLifecycle(ApplicationLifecycle::eLowMemory);

    const Types expected = {EventType::eApplicationPause,
                            EventType::eApplicationResume,
                            EventType::eApplicationLowMemory};
    EXPECT_EQ(recorder_.types(), expected);
    for (const RecordedEvent& event : recorder_.events()) {
        EXPECT_EQ(event.window_id, vne::events::kInvalidWindowId);
    }
}

}  // namespace
}  // namespace vne::xwin::test
