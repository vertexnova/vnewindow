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

/* The rules every backend shares. FakePlatform stands in for the window system. */

#include "common/window_registry.h"

#include "common/event_recorder.h"
#include "common/fake_platform.h"

#include <gtest/gtest.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace vne::xwin::test {
namespace {

using vne::events::EventType;
using vne::events::Input;
using vne::events::KeyCode;
using vne::events::MouseButton;
using Types = std::vector<EventType>;

class WindowControllerTest : public ::testing::Test {
   protected:
    /** Connects and opens a window, then forgets the calls and events that took. */
    void open(const WindowDescriptor& descriptor = WindowDescriptor("test", 100U, 50U)) {
        registry_ = std::make_unique<WindowRegistry>(std::make_unique<FakePlatform>(state_));
        std::string error;
        ASSERT_TRUE(registry_->connect(error));
        window_ = registry_->openWindow(descriptor);
        ASSERT_NE(window_, nullptr);
        state_->calls.clear();
        recorder_.clear();
    }
    [[nodiscard]] WindowController& controller() const { return WindowController::from(*window_); }

    std::shared_ptr<FakeState> state_ = std::make_shared<FakeState>();
    EventRecorder recorder_;
    std::unique_ptr<WindowRegistry> registry_;
    std::shared_ptr<Window> window_;
};

// ---------------------------------------------------------------------------
// Creation
// ---------------------------------------------------------------------------

TEST_F(WindowControllerTest, GeometryReportedDuringCreationIsStoredWithoutEvents) {
    WindowRegistry registry(std::make_unique<FakePlatform>(state_));
    std::string error;
    ASSERT_TRUE(registry.connect(error));

    WindowDescriptor descriptor("created", 100U, 50U);
    descriptor.position = {7, 9};
    const auto window = registry.openWindow(descriptor);

    ASSERT_NE(window, nullptr);
    EXPECT_EQ(window->getSize(), (WindowSize{100U, 50U}));
    EXPECT_EQ(window->getFramebufferSize(), (WindowSize{200U, 100U}));
    EXPECT_FLOAT_EQ(window->getDpiScale(), kFakeScale);
    EXPECT_EQ(window->getPosition(), (WindowPosition{7, 9}));
    EXPECT_TRUE(recorder_.events().empty());
}

TEST_F(WindowControllerTest, DescriptorSettingsAreAppliedBeforeTheWindowIsShown) {
    WindowRegistry registry(std::make_unique<FakePlatform>(state_));
    std::string error;
    ASSERT_TRUE(registry.connect(error));

    WindowDescriptor descriptor("settings", 100U, 50U);
    descriptor.limits.has_min_size = true;
    descriptor.resizable = false;
    descriptor.always_on_top = true;
    descriptor.cursor = WindowCursor::eHidden;
    descriptor.mode = WindowMode::eMaximized;
    const auto window = registry.openWindow(descriptor);

    ASSERT_NE(window, nullptr);
    const std::vector<std::string> expected =
        {"connect", "create", "setLimits", "setResizable", "setAlwaysOnTop", "setCursor", "setMode", "show"};
    EXPECT_EQ(state_->calls, expected);
}

TEST_F(WindowControllerTest, HiddenDescriptorIsNotShown) {
    WindowDescriptor descriptor("hidden", 100U, 50U);
    descriptor.visible = false;
    ASSERT_NO_FATAL_FAILURE(open(descriptor));
    EXPECT_FALSE(window_->isVisible());

    window_->show();
    window_->show();

    EXPECT_TRUE(window_->isVisible());
    EXPECT_EQ(state_->calls, std::vector<std::string>{"show"});
}

TEST_F(WindowControllerTest, ZeroSizeBecomesOneByOne) {
    ASSERT_NO_FATAL_FAILURE(open(WindowDescriptor("zero", 0U, 0U)));
    EXPECT_EQ(window_->getSize(), (WindowSize{1U, 1U}));
}

// ---------------------------------------------------------------------------
// Closing
// ---------------------------------------------------------------------------

TEST_F(WindowControllerTest, UserCloseHidesTheWindowAndKeepsTheNativeHandle) {
    ASSERT_NO_FATAL_FAILURE(open());

    controller().requestClose();
    controller().requestClose();

    EXPECT_EQ(recorder_.types(), Types{EventType::eWindowClose});
    EXPECT_FALSE(window_->isOpen());
    EXPECT_FALSE(window_->isVisible());
    EXPECT_EQ(window_->getNativeHandle().x11_window_id, kFakeWindowId);
    EXPECT_EQ(state_->calls, std::vector<std::string>{"hide"});
}

TEST_F(WindowControllerTest, UserCloseDoesNotHideWhereHidingIsUnsupported) {
    state_->capabilities.hide = false;
    ASSERT_NO_FATAL_FAILURE(open());

    controller().requestClose();

    EXPECT_FALSE(window_->isOpen());
    EXPECT_TRUE(state_->calls.empty());
}

TEST_F(WindowControllerTest, CloseDestroysOnceAndQueuesNoCloseEvent) {
    ASSERT_NO_FATAL_FAILURE(open());

    window_->close();
    window_->close();

    EXPECT_TRUE(recorder_.events().empty());
    EXPECT_FALSE(window_->isOpen());
    EXPECT_EQ(window_->getNativeHandle().x11_window_id, 0U);
    EXPECT_EQ(window_->getNativeHandle().api, WindowAPI::eX11Window);
    EXPECT_EQ(state_->count("destroy"), 1);
}

TEST_F(WindowControllerTest, CloseAfterUserCloseDestroysTheNativeWindow) {
    ASSERT_NO_FATAL_FAILURE(open());
    controller().requestClose();
    EXPECT_EQ(state_->count("destroy"), 0);

    window_->close();

    EXPECT_EQ(state_->count("destroy"), 1);
    EXPECT_EQ(recorder_.types(), Types{EventType::eWindowClose});
}

TEST_F(WindowControllerTest, DestructionByTheWindowSystemQueuesOneCloseEvent) {
    ASSERT_NO_FATAL_FAILURE(open());

    controller().notifyDestroyed();
    controller().notifyDestroyed();

    EXPECT_EQ(recorder_.types(), Types{EventType::eWindowClose});
    EXPECT_FALSE(window_->isOpen());
    EXPECT_EQ(window_->getNativeHandle().x11_window_id, 0U);
}

TEST_F(WindowControllerTest, DestructionAfterUserCloseAddsNoSecondCloseEvent) {
    ASSERT_NO_FATAL_FAILURE(open());

    controller().requestClose();
    controller().notifyDestroyed();

    EXPECT_EQ(recorder_.types(), Types{EventType::eWindowClose});
}

TEST_F(WindowControllerTest, EveryWayOfClosingRestoresTheCursor) {
    const std::vector<std::function<void(WindowController&)>> ways = {
        [](WindowController& c) { c.requestClose(); },
        [](WindowController& c) { c.close(); },
    };
    for (const auto& closeWindow : ways) {
        ASSERT_NO_FATAL_FAILURE(open());
        window_->setCursor(WindowCursor::eDisabled);

        closeWindow(controller());

        EXPECT_EQ(state_->count("setCursor normal"), 1);
        EXPECT_EQ(window_->getCursor(), WindowCursor::eNormal);
    }
}

TEST_F(WindowControllerTest, ClosedWindowIgnoresCommandsAndReports) {
    ASSERT_NO_FATAL_FAILURE(open());
    window_->close();
    state_->calls.clear();

    window_->resize(10U, 10U);
    window_->setTitle("late");
    window_->show();
    window_->minimize();
    window_->restore();
    window_->setFullscreen(true);
    controller().dispatchKey(KeyCode::eA, true, 0);
    controller().dispatchText("a");
    controller().dispatchMouseButton(MouseButton::eLeft, true, 0.0, 0.0, 0);
    controller().dispatchMouseMove(1.0, 1.0, 0);
    controller().dispatchScroll(0.0F, 1.0F, 0.0, 0.0, 0);
    controller().dispatchTouch(1U, 0.0, 0.0, TouchPhase::eDown, 0);
    controller().notifyResize({1U, 1U}, {1U, 1U});
    controller().notifyMove({1, 1});
    controller().notifyScale(3.0F);
    controller().notifyFocus(true);
    controller().notifyMinimized(true);
    controller().notifySafeArea(1.0F, 1.0F, 1.0F, 1.0F);

    EXPECT_TRUE(state_->calls.empty());
    EXPECT_TRUE(recorder_.events().empty());
    EXPECT_EQ(window_->getTitle(), "test");
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

TEST_F(WindowControllerTest, SecondPressOfAHeldKeyIsARepeat) {
    ASSERT_NO_FATAL_FAILURE(open());

    controller().dispatchKey(KeyCode::eA, true, 0);
    controller().dispatchKey(KeyCode::eA, true, 0);
    controller().dispatchKey(KeyCode::eA, false, 0);
    controller().dispatchKey(KeyCode::eA, true, 0);

    const Types expected = {EventType::eKeyPressed,
                            EventType::eKeyRepeat,
                            EventType::eKeyReleased,
                            EventType::eKeyPressed};
    EXPECT_EQ(recorder_.types(), expected);
}

TEST_F(WindowControllerTest, FocusLossReleasesHeldInputBeforeTheFocusEvent) {
    ASSERT_NO_FATAL_FAILURE(open());
    controller().notifyFocus(true);
    controller().dispatchKey(KeyCode::eW, true, 0);
    controller().dispatchMouseButton(MouseButton::eRight, true, 1.0, 2.0, 0);
    controller().dispatchMouseMove(30.0, 40.0, 0);
    recorder_.clear();

    controller().notifyFocus(false);

    const auto& events = recorder_.events();
    ASSERT_EQ(events.size(), 3U);
    EXPECT_EQ(events[0].type, EventType::eKeyReleased);
    EXPECT_EQ(events[0].key, KeyCode::eW);
    EXPECT_EQ(events[1].type, EventType::eMouseButtonReleased);
    EXPECT_EQ(events[1].button, MouseButton::eRight);
    EXPECT_DOUBLE_EQ(events[1].x, 30.0);
    EXPECT_DOUBLE_EQ(events[1].y, 40.0);
    EXPECT_EQ(events[2].type, EventType::eWindowFocus);
    EXPECT_FALSE(events[2].focused);
    EXPECT_FALSE(Input::isKeyPressed(static_cast<int>(KeyCode::eW)));
    EXPECT_FALSE(Input::isMouseButtonPressed(static_cast<int>(MouseButton::eRight)));
}

TEST_F(WindowControllerTest, EveryWayOfClosingReleasesHeldInput) {
    const std::vector<std::function<void(WindowController&)>> ways = {
        [](WindowController& c) { c.requestClose(); },
        [](WindowController& c) { c.close(); },
        [](WindowController& c) { c.notifyDestroyed(); },
    };
    for (const auto& closeWindow : ways) {
        ASSERT_NO_FATAL_FAILURE(open());
        controller().dispatchKey(KeyCode::eSpace, true, 0);
        ASSERT_TRUE(Input::isKeyPressed(static_cast<int>(KeyCode::eSpace)));
        recorder_.clear();

        closeWindow(controller());

        ASSERT_FALSE(recorder_.events().empty());
        EXPECT_EQ(recorder_.events().front().type, EventType::eKeyReleased);
        EXPECT_FALSE(Input::isKeyPressed(static_cast<int>(KeyCode::eSpace)));
    }
}

TEST_F(WindowControllerTest, HeldPointerCountsMovementPastEveryEdge) {
    ASSERT_NO_FATAL_FAILURE(open());  // 100 x 50
    controller().dispatchMouseMove(90.0, 40.0, 0);
    controller().notifyPointerLock(true);

    controller().dispatchMouseDelta(500.0, 300.0, 0);
    controller().dispatchMouseDelta(-2000.5, -1000.25, 0);
    controller().dispatchMouseDelta(0.0, 0.0, 0);

    const auto& events = recorder_.events();
    ASSERT_EQ(events.size(), 3U);
    EXPECT_DOUBLE_EQ(events[1].x, 590.0);
    EXPECT_DOUBLE_EQ(events[1].y, 340.0);
    EXPECT_DOUBLE_EQ(events[2].x, -1410.5);
    EXPECT_DOUBLE_EQ(events[2].y, -660.25);
}

TEST_F(WindowControllerTest, HeldPointerIgnoresPositionsFromTheWindowSystem) {
    ASSERT_NO_FATAL_FAILURE(open());
    controller().notifyPointerLock(true);
    controller().dispatchMouseDelta(300.0, 200.0, 0);
    recorder_.clear();

    controller().dispatchMouseMove(5.0, 6.0, 0);
    controller().dispatchMouseButton(MouseButton::eLeft, true, 5.0, 6.0, 0);
    controller().dispatchMouseButton(MouseButton::eLeft, false, 5.0, 6.0, 0);
    controller().dispatchScroll(0.0F, 1.0F, 5.0, 6.0, 0);

    const auto& events = recorder_.events();
    ASSERT_EQ(events.size(), 3U);
    EXPECT_EQ(events[0].type, EventType::eMouseButtonPressed);
    for (const RecordedEvent& event : events) {
        EXPECT_DOUBLE_EQ(event.x, 300.0);
        EXPECT_DOUBLE_EQ(event.y, 200.0);
    }
}

TEST_F(WindowControllerTest, FreePointerReportsPositionsAndNoMovement) {
    ASSERT_NO_FATAL_FAILURE(open());
    controller().dispatchMouseDelta(10.0, 10.0, 0);
    EXPECT_TRUE(recorder_.events().empty());

    controller().notifyPointerLock(true);
    controller().dispatchMouseDelta(300.0, 200.0, 0);
    controller().notifyPointerLock(false);
    recorder_.clear();
    controller().dispatchMouseMove(5.0, 6.0, 0);

    ASSERT_EQ(recorder_.events().size(), 1U);
    EXPECT_DOUBLE_EQ(recorder_.events()[0].x, 5.0);
    EXPECT_DOUBLE_EQ(recorder_.events()[0].y, 6.0);
}

TEST_F(WindowControllerTest, ClosedWindowCannotHoldThePointer) {
    ASSERT_NO_FATAL_FAILURE(open());
    controller().notifyPointerLock(true);
    controller().requestClose();
    recorder_.clear();

    controller().notifyPointerLock(true);
    controller().dispatchMouseDelta(1.0, 1.0, 0);

    EXPECT_TRUE(recorder_.events().empty());
}

TEST_F(WindowControllerTest, ControlCharactersAreNotText) {
    ASSERT_NO_FATAL_FAILURE(open());

    for (const char* text : {"", "\b", "\r", "\x1B", "\x7F"}) {
        controller().dispatchText(text);
    }
    controller().dispatchText(nullptr);
    EXPECT_TRUE(recorder_.events().empty());

    controller().dispatchText("\xC3\xA9");
    ASSERT_EQ(recorder_.events().size(), 1U);
    EXPECT_EQ(recorder_.events()[0].text, "\xC3\xA9");
}

TEST_F(WindowControllerTest, UnknownKeysAndButtonsAndEmptyScrollsAreDropped) {
    ASSERT_NO_FATAL_FAILURE(open());

    controller().dispatchKey(KeyCode::eUnknown, true, 0);
    controller().dispatchMouseButton(MouseButton::eUnknown, true, 0.0, 0.0, 0);
    controller().dispatchScroll(0.0F, 0.0F, 5.0, 5.0, 0);

    EXPECT_TRUE(recorder_.events().empty());
}

TEST_F(WindowControllerTest, DescriptorMappingOverridesTheBuiltInTable) {
    WindowDescriptor descriptor("mapped", 100U, 50U);
    descriptor.input_mapping = std::make_shared<WindowInputMapping>();
    descriptor.input_mapping->native_key_to_events = [](WindowAPI, uint64_t) { return KeyCode::eF1; };
    ASSERT_NO_FATAL_FAILURE(open(descriptor));

    EXPECT_EQ(controller().mapKey(1U), KeyCode::eF1);
}

// ---------------------------------------------------------------------------
// State reports
// ---------------------------------------------------------------------------

TEST_F(WindowControllerTest, UnchangedReportsQueueNoEvents) {
    ASSERT_NO_FATAL_FAILURE(open());

    controller().notifyResize(window_->getSize(), window_->getFramebufferSize());
    controller().notifyMove(window_->getPosition());
    controller().notifyScale(window_->getDpiScale());
    controller().notifyScale(0.0F);
    controller().notifyFocus(false);
    controller().notifyMinimized(false);
    controller().notifySafeArea(0.0F, 0.0F, 0.0F, 0.0F);

    EXPECT_TRUE(recorder_.events().empty());
}

TEST_F(WindowControllerTest, FramebufferChangeAloneQueuesAResize) {
    ASSERT_NO_FATAL_FAILURE(open());

    controller().notifyResize({100U, 50U}, {300U, 150U});

    ASSERT_EQ(recorder_.types(), Types{EventType::eWindowResize});
    EXPECT_EQ(recorder_.events()[0].width, 100U);
    EXPECT_EQ(window_->getFramebufferSize(), (WindowSize{300U, 150U}));
}

TEST_F(WindowControllerTest, MinimizeAndRestoreFollowTheReportedState) {
    ASSERT_NO_FATAL_FAILURE(open());

    window_->minimize();
    EXPECT_FALSE(window_->isMinimized()) << "the window system has not answered yet";
    controller().notifyMinimized(true);
    EXPECT_TRUE(window_->isMinimized());
    window_->restore();
    controller().notifyMinimized(false);

    EXPECT_FALSE(window_->isMinimized());
    EXPECT_EQ(state_->calls, (std::vector<std::string>{"minimize", "restore"}));
    EXPECT_EQ(recorder_.types(), (Types{EventType::eWindowMinimize, EventType::eWindowRestore}));
}

TEST_F(WindowControllerTest, RestoreLeavesMaximizedWhenNotMinimized) {
    ASSERT_NO_FATAL_FAILURE(open());
    window_->maximize();
    ASSERT_EQ(window_->getWindowMode(), WindowMode::eMaximized);

    window_->restore();

    EXPECT_EQ(window_->getWindowMode(), WindowMode::eWindowed);
    EXPECT_EQ(state_->count("restore"), 0);
}

TEST_F(WindowControllerTest, LeavingFullscreenDoesNotTouchOtherModes) {
    ASSERT_NO_FATAL_FAILURE(open());
    window_->maximize();

    window_->setFullscreen(false);
    EXPECT_EQ(window_->getWindowMode(), WindowMode::eMaximized);

    window_->setFullscreen(true);
    EXPECT_TRUE(window_->isFullscreen());
    window_->setFullscreen(false);
    EXPECT_EQ(window_->getWindowMode(), WindowMode::eWindowed);
}

TEST_F(WindowControllerTest, SameModeIsResentOnlyForAChosenMonitor) {
    ASSERT_NO_FATAL_FAILURE(open());
    window_->setWindowMode(WindowMode::eFullscreen);
    window_->setWindowMode(WindowMode::eFullscreen);
    EXPECT_EQ(state_->count("setMode"), 1);

    window_->setWindowMode(WindowMode::eFullscreen, 0U);
    EXPECT_EQ(state_->count("setMode"), 2);
}

// ---------------------------------------------------------------------------
// Capabilities
// ---------------------------------------------------------------------------

struct CapabilityCase {
    const char* name;
    bool WindowCapabilities::* capability;
    std::function<void(Window&)> command;
    const char* native_call;
};

WindowLimits minimumSize() {
    WindowLimits limits;
    limits.min_size = {10U, 10U};
    limits.has_min_size = true;
    return limits;
}

const std::vector<uint8_t> kOnePixel(4U);

const CapabilityCase kCapabilityCases[] = {
    {"Resize", &WindowCapabilities::resize, [](Window& w) { w.resize(10U, 20U); }, "setSize"},
    {"Position", &WindowCapabilities::position, [](Window& w) { w.setPosition(1, 2); }, "setPosition"},
    {"Resizable", &WindowCapabilities::resizable, [](Window& w) { w.setResizable(false); }, "setResizable"},
    {"Limits", &WindowCapabilities::resizable, [](Window& w) { w.setWindowLimits(minimumSize()); }, "setLimits"},
    {"Hide", &WindowCapabilities::hide, [](Window& w) { w.hide(); }, "hide"},
    {"Minimize", &WindowCapabilities::minimize, [](Window& w) { w.minimize(); }, "minimize"},
    {"Maximize", &WindowCapabilities::maximize, [](Window& w) { w.maximize(); }, "setMode"},
    {"Fullscreen", &WindowCapabilities::fullscreen, [](Window& w) { w.setFullscreen(true); }, "setMode"},
    {"Borderless",
     &WindowCapabilities::fullscreen,
     [](Window& w) { w.setWindowMode(WindowMode::eBorderless); },
     "setMode"},
    {"AlwaysOnTop", &WindowCapabilities::always_on_top, [](Window& w) { w.setAlwaysOnTop(true); }, "setAlwaysOnTop"},
    {"Cursor", &WindowCapabilities::cursor, [](Window& w) { w.setCursor(WindowCursor::eHidden); }, "setCursor"},
    {"Icon", &WindowCapabilities::icon, [](Window& w) { w.setWindowIcon(kOnePixel, 1U, 1U); }, "setIcon"},
};

TEST_F(WindowControllerTest, CommandReachesTheBackendOnlyWhenSupported) {
    for (const CapabilityCase& test_case : kCapabilityCases) {
        SCOPED_TRACE(test_case.name);
        state_->capabilities = allCapabilities();
        ASSERT_NO_FATAL_FAILURE(open());
        test_case.command(*window_);
        EXPECT_EQ(state_->count(test_case.native_call), 1);

        state_->capabilities.*test_case.capability = false;
        ASSERT_NO_FATAL_FAILURE(open());
        test_case.command(*window_);
        EXPECT_TRUE(state_->calls.empty());
    }
}

TEST_F(WindowControllerTest, TransparencyNeedsBothTheRequestAndTheCapability) {
    WindowDescriptor descriptor("transparent", 100U, 50U);
    ASSERT_NO_FATAL_FAILURE(open(descriptor));
    EXPECT_FALSE(window_->isTransparent());

    descriptor.transparent = true;
    ASSERT_NO_FATAL_FAILURE(open(descriptor));
    EXPECT_TRUE(window_->isTransparent());

    state_->capabilities.transparency = false;
    ASSERT_NO_FATAL_FAILURE(open(descriptor));
    EXPECT_FALSE(window_->isTransparent());
}

// ---------------------------------------------------------------------------
// Argument checks
// ---------------------------------------------------------------------------

TEST_F(WindowControllerTest, ZeroResizeIsIgnored) {
    ASSERT_NO_FATAL_FAILURE(open());

    window_->resize(0U, 10U);
    window_->resize(10U, 0U);

    EXPECT_TRUE(state_->calls.empty());
}

TEST_F(WindowControllerTest, IconWithBadSizeOrTooFewPixelsIsIgnored) {
    ASSERT_NO_FATAL_FAILURE(open());
    constexpr uint32_t kTooLarge = 4097U;
    const std::vector<uint8_t> pixels(static_cast<std::size_t>(kTooLarge) * 4U);

    window_->setWindowIcon(pixels, 0U, 1U);
    window_->setWindowIcon(pixels, 1U, 0U);
    window_->setWindowIcon(pixels, kTooLarge, 1U);
    window_->setWindowIcon(pixels, 1U, kTooLarge);
    window_->setWindowIcon(std::span(pixels).first(15U), 2U, 2U);
    EXPECT_TRUE(state_->calls.empty());

    window_->setWindowIcon(pixels, 2U, 2U);
    EXPECT_EQ(state_->count("setIcon"), 1);
    EXPECT_EQ(state_->icon_bytes, 16U) << "the backend gets exactly width * height * 4 bytes";
}

}  // namespace
}  // namespace vne::xwin::test
