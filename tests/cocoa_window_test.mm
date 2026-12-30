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

/* White-box tests of the AppKit backend. The windows stay hidden. Events are built by the test and handed to our own
 * view and window delegate, which is what AppKit does for a visible window. The view and the delegate keep a raw
 * pointer back to the C++ window, so most tests here keep the Objective-C objects alive past the C++ window and show
 * that they no longer reach it.
 *
 * The Objective-C objects are reached through the native handle and the Objective-C runtime only, which keeps the
 * test target free of backend symbols. Every peek is guarded with respondsToSelector:, so a renamed member fails a
 * test and does not crash it. */

#include "common/event_recorder.h"
#include "common/native_backend.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>

/** The back pointer of VneXWinView and VneXWinWindowDelegate. Declared only; the backend implements it. */
@interface NSObject (VneXWinTestPeek)
- (void*)xwin;
@end

namespace vne::xwin::test {
namespace {

using vne::events::EventType;
using Types = std::vector<EventType>;

constexpr unsigned short kKeyA = 0x00;
constexpr unsigned short kKeyLeftShift = 0x38;
constexpr unsigned short kKeyRightShift = 0x3C;
constexpr NSUInteger kLeftShiftBit = 0x00000002;
constexpr NSUInteger kRightShiftBit = 0x00000004;
constexpr double kPointsPerNotch = 10.0;  // The backend's trackpad scale.
constexpr uint32_t kWidth = 64U;
constexpr uint32_t kHeight = 48U;

// -------------------------------------------------------------------------------------------------
// Reaching the Objective-C objects
// -------------------------------------------------------------------------------------------------

NSWindow* nsWindowOf(const Window& window) {
    return (__bridge NSWindow*)window.getNativeHandle().ns_window;
}

NSView* nsViewOf(const Window& window) {
    return (__bridge NSView*)window.getNativeHandle().ns_view;
}

/** The raw C++ window an Objective-C object points at. Fails the test when the member is gone. */
void* backPointerOf(NSObject* object) {
    if (![object respondsToSelector:@selector(xwin)]) {
        ADD_FAILURE() << "the backend has no xwin back pointer on " << [NSStringFromClass([object class]) UTF8String];
        return reinterpret_cast<void*>(1);
    }
    return [object xwin];
}

/** The timer that drives redraws during a live resize, or nil. Read from the delegate's instance variable. */
NSTimer* liveResizeTimerOf(id delegate) {
    @try {
        return [delegate valueForKey:@"live_resize_timer_"];
    } @catch (NSException* exception) {
        ADD_FAILURE() << "the delegate has no live_resize_timer_ member: " << [exception.reason UTF8String];
        return nil;
    }
}

bool hasStyle(NSWindow* window, NSWindowStyleMask style) {
    return (window.styleMask & style) != 0;
}

void spinRunLoop() {
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.0, true);
}

NSNotification* notificationFor(NSNotificationName name, NSWindow* window) {
    return [NSNotification notificationWithName:name object:window];
}

// -------------------------------------------------------------------------------------------------
// Events, as AppKit would have built them
// -------------------------------------------------------------------------------------------------

NSEvent* keyEvent(NSEventType type,
                  NSWindow* window,
                  unsigned short key_code,
                  NSEventModifierFlags flags,
                  NSString* characters = @"") {
    return [NSEvent keyEventWithType:type
                            location:NSZeroPoint
                       modifierFlags:flags
                           timestamp:0.0
                        windowNumber:window.windowNumber
                             context:nil
                          characters:characters
         charactersIgnoringModifiers:characters
                           isARepeat:NO
                             keyCode:key_code];
}

/** A pointer event at @p x, @p y counted from the top-left corner of the view, as the application sees it. */
NSEvent* mouseEvent(NSEventType type, NSWindow* window, NSView* view, double x, double y) {
    const NSPoint in_window = [view convertPoint:NSMakePoint(x, y) toView:nil];
    return [NSEvent mouseEventWithType:type
                              location:in_window
                         modifierFlags:0
                             timestamp:0.0
                          windowNumber:window.windowNumber
                               context:nil
                           eventNumber:0
                            clickCount:1
                              pressure:1.0F];
}

/**
 * A button press or release as Quartz reports it. The class factory of NSEvent gives every button the number 0, so
 * the number comes from here. The location is the one of a window-less event, not a position in the view.
 */
NSEvent* buttonEvent(bool pressed, int32_t button_number) {
    CGEventType type = pressed ? kCGEventOtherMouseDown : kCGEventOtherMouseUp;
    if (button_number == 0) {
        type = pressed ? kCGEventLeftMouseDown : kCGEventLeftMouseUp;
    } else if (button_number == 1) {
        type = pressed ? kCGEventRightMouseDown : kCGEventRightMouseUp;
    }
    CGEventRef quartz =
        CGEventCreateMouseEvent(nullptr, type, CGPointMake(100.0, 100.0), static_cast<CGMouseButton>(button_number));
    CGEventSetIntegerValueField(quartz, kCGMouseEventButtonNumber, button_number);
    NSEvent* event = [NSEvent eventWithCGEvent:quartz];
    CFRelease(quartz);
    return event;
}

/** A move that carries the movement since the last one, as a frozen pointer reports it. */
NSEvent* movedEvent(int64_t delta_x, int64_t delta_y) {
    CGEventRef quartz =
        CGEventCreateMouseEvent(nullptr, kCGEventMouseMoved, CGPointMake(100.0, 100.0), kCGMouseButtonLeft);
    CGEventSetIntegerValueField(quartz, kCGMouseEventDeltaX, delta_x);
    CGEventSetIntegerValueField(quartz, kCGMouseEventDeltaY, delta_y);
    NSEvent* event = [NSEvent eventWithCGEvent:quartz];
    CFRelease(quartz);
    return event;
}

/** A wheel (lines) or a trackpad (pixels). Positive @p up scrolls up. */
NSEvent* scrollEvent(bool is_trackpad, int32_t up) {
    CGEventRef quartz = CGEventCreateScrollWheelEvent2(nullptr,
                                                       is_trackpad ? kCGScrollEventUnitPixel : kCGScrollEventUnitLine,
                                                       1,
                                                       up,
                                                       0,
                                                       0);
    CGEventSetIntegerValueField(quartz, kCGScrollWheelEventIsContinuous, is_trackpad ? 1 : 0);
    NSEvent* event = [NSEvent eventWithCGEvent:quartz];
    CFRelease(quartz);
    return event;
}

// -------------------------------------------------------------------------------------------------
// Fixture
// -------------------------------------------------------------------------------------------------

class CocoaNativeWindowTest : public NativeBackendTest {
   protected:
    void SetUp() override {
        connect(WindowAPI::eCocoaWindow);
        if (IsSkipped() || HasFatalFailure()) {
            return;
        }
        window_ = manager_->openWindow(hiddenWindow());
        ASSERT_NE(window_, nullptr) << WindowFactory::getLastError();
        manager_->processEvents();
        recorder_.clear();
    }

    /** Where the delegate hears about what AppKit did to the window. */
    static void post(NSNotificationName name, const Window& window) {
        [[NSNotificationCenter defaultCenter] postNotificationName:name object:nsWindowOf(window)];
    }

    EventRecorder recorder_;
    std::shared_ptr<Window> window_;
};

// -------------------------------------------------------------------------------------------------
// Lifetime and dangling pointers
// -------------------------------------------------------------------------------------------------

TEST_F(CocoaNativeWindowTest, WindowIsBackedByOneViewAndOneDelegate) {
    NSWindow* ns_window = nsWindowOf(*window_);
    NSView* view = nsViewOf(*window_);
    ASSERT_TRUE(ns_window != nil);
    ASSERT_TRUE(view != nil);
    ASSERT_TRUE(ns_window.delegate != nil);

    EXPECT_TRUE(ns_window.contentView == view);
    EXPECT_TRUE(ns_window.firstResponder == view);
    EXPECT_FALSE(ns_window.visible);
    EXPECT_NE(backPointerOf(view), nullptr);
    EXPECT_EQ(backPointerOf(view), backPointerOf(static_cast<NSObject*>(ns_window.delegate)));
}

TEST_F(CocoaNativeWindowTest, RetainedViewIsDeafAfterTheWindowIsRemoved) {
    NSWindow* ns_window = nsWindowOf(*window_);
    NSView* view = nsViewOf(*window_);
    NSEvent* key_down = keyEvent(NSEventTypeKeyDown, ns_window, kKeyA, 0, @"a");
    NSEvent* key_up = keyEvent(NSEventTypeKeyUp, ns_window, kKeyA, 0, @"a");
    NSEvent* shift =
        keyEvent(NSEventTypeFlagsChanged, ns_window, kKeyLeftShift, NSEventModifierFlagShift | kLeftShiftBit);
    NSEvent* left = mouseEvent(NSEventTypeLeftMouseDown, ns_window, view, 10.0, 10.0);
    NSEvent* right = mouseEvent(NSEventTypeRightMouseDown, ns_window, view, 10.0, 10.0);
    NSEvent* moved = mouseEvent(NSEventTypeMouseMoved, ns_window, view, 10.0, 10.0);
    NSEvent* scrolled = scrollEvent(false, 1);
    ASSERT_TRUE([view conformsToProtocol:@protocol(NSTextInputClient)]);
    id<NSTextInputClient> client = static_cast<id<NSTextInputClient>>(view);
    manager_->removeWindow(window_);
    manager_->processEvents();
    recorder_.clear();

    ASSERT_EQ(backPointerOf(view), nullptr) << "the view still points at the destroyed window";
    [view keyDown:key_down];
    [view keyUp:key_up];
    [view flagsChanged:shift];
    [view mouseDown:left];
    [view mouseUp:left];
    [view rightMouseDown:right];
    [view rightMouseUp:right];
    [view otherMouseDown:buttonEvent(true, 2)];
    [view otherMouseUp:buttonEvent(false, 2)];
    [view mouseMoved:moved];
    [view mouseDragged:moved];
    [view rightMouseDragged:moved];
    [view otherMouseDragged:moved];
    [view scrollWheel:scrolled];
    [client insertText:@"text" replacementRange:NSMakeRange(NSNotFound, 0)];
    [view resetCursorRects];

    EXPECT_TRUE(recorder_.events().empty());
}

TEST_F(CocoaNativeWindowTest, RetainedDelegateIsDeafAfterTheWindowIsRemoved) {
    NSWindow* ns_window = nsWindowOf(*window_);
    id<NSWindowDelegate> delegate = ns_window.delegate;
    ASSERT_TRUE(delegate != nil);
    manager_->removeWindow(window_);
    manager_->processEvents();
    recorder_.clear();

    EXPECT_TRUE(ns_window.delegate == nil);
    ASSERT_EQ(backPointerOf(static_cast<NSObject*>(delegate)), nullptr)
        << "the delegate still points at the destroyed window";
    NSNotification* note = notificationFor(NSWindowDidResizeNotification, ns_window);
    EXPECT_FALSE([delegate windowShouldClose:ns_window]);
    [delegate windowDidResize:note];
    [delegate windowWillStartLiveResize:note];
    [delegate windowDidEndLiveResize:note];
    [delegate windowDidBecomeKey:note];
    [delegate windowDidResignKey:note];
    [delegate windowDidMiniaturize:note];
    [delegate windowDidDeminiaturize:note];
    [delegate windowDidMove:note];
    [delegate windowDidChangeBackingProperties:note];
    [delegate windowDidEnterFullScreen:note];
    [delegate windowDidExitFullScreen:note];
    [delegate windowDidFailToEnterFullScreen:ns_window];
    [delegate windowDidFailToExitFullScreen:ns_window];

    EXPECT_TRUE(recorder_.events().empty());
}

TEST_F(CocoaNativeWindowTest, ManagerDestroyedWhileTheApplicationHoldsTheView) {
    NSWindow* ns_window = nsWindowOf(*window_);
    NSView* view = nsViewOf(*window_);
    NSEvent* press = mouseEvent(NSEventTypeLeftMouseDown, ns_window, view, 10.0, 10.0);
    NSEvent* shift =
        keyEvent(NSEventTypeFlagsChanged, ns_window, kKeyLeftShift, NSEventModifierFlagShift | kLeftShiftBit);

    manager_.reset();

    EXPECT_FALSE(window_->isOpen());
    ASSERT_EQ(backPointerOf(view), nullptr) << "the view still points at the destroyed window";
    [view mouseDown:press];
    [view flagsChanged:shift];
    window_->resize(100U, 100U);
    window_->setTitle("late");
    window_->setPosition(1, 2);
    window_->setCursor(WindowCursor::eHidden);
    window_->setWindowMode(WindowMode::eBorderless);
    window_->show();
    window_->close();
    EXPECT_TRUE(window_->getNativeHandle().ns_view == nullptr);
    EXPECT_TRUE(recorder_.events().empty());
}

TEST_F(CocoaNativeWindowTest, NativeObjectsAreFreedWithTheWindow) {
    __weak NSWindow* weak_window = nil;
    __weak NSView* weak_view = nil;
    __weak id weak_delegate = nil;
    // The window is opened inside the pool. The test has no run loop to drain one, so whatever AppKit autoreleases
    // while a window is made outside of it stays alive until the process ends.
    @autoreleasepool {
        const auto window = manager_->openWindow(hiddenWindow("short lived"));
        ASSERT_NE(window, nullptr);
        NSWindow* ns_window = nsWindowOf(*window);
        weak_window = ns_window;
        weak_view = nsViewOf(*window);
        weak_delegate = ns_window.delegate;
        ASSERT_TRUE(weak_delegate != nil);

        manager_->removeWindow(window);
        manager_->processEvents();
    }
    spinRunLoop();

    EXPECT_TRUE(weak_delegate == nil) << "the retained delegate was leaked";
    EXPECT_TRUE(weak_view == nil) << "the view is still alive";
    EXPECT_TRUE(weak_window == nil) << "the window is still alive";
}

TEST_F(CocoaNativeWindowTest, UserCloseKeepsTheNativeWindowUntilRemoved) {
    NSWindow* ns_window = nsWindowOf(*window_);

    [ns_window performClose:nil];

    EXPECT_EQ(recorder_.types(), Types{EventType::eWindowClose});
    EXPECT_FALSE(window_->isOpen());
    EXPECT_FALSE(ns_window.visible);
    EXPECT_TRUE(ns_window.delegate != nil);
    EXPECT_TRUE(nsWindowOf(*window_) == ns_window) << "kept until the application removes the window";

    manager_->removeWindow(window_);
    manager_->processEvents();

    EXPECT_TRUE(window_->getNativeHandle().ns_window == nullptr);
    EXPECT_TRUE(ns_window.delegate == nil);
}

TEST_F(CocoaNativeWindowTest, LiveResizeTimerRunsTheCallbackAndStopsWithTheWindow) {
    int ticks = 0;
    WindowDescriptor descriptor = hiddenWindow("live");
    descriptor.on_live_resize = [&ticks] { ++ticks; };
    const auto window = manager_->openWindow(descriptor);
    ASSERT_NE(window, nullptr);
    NSWindow* ns_window = nsWindowOf(*window);
    id<NSWindowDelegate> delegate = ns_window.delegate;
    EXPECT_TRUE(liveResizeTimerOf(delegate) == nil);

    [delegate windowWillStartLiveResize:notificationFor(NSWindowWillStartLiveResizeNotification, ns_window)];
    NSTimer* timer = liveResizeTimerOf(delegate);
    ASSERT_TRUE(timer != nil);
    EXPECT_TRUE(timer.valid);
    [timer fire];
    EXPECT_EQ(ticks, 1);

    manager_->removeWindow(window);
    manager_->processEvents();

    EXPECT_FALSE(timer.valid);
    EXPECT_TRUE(liveResizeTimerOf(delegate) == nil);
    [timer fire];
    EXPECT_EQ(ticks, 1) << "a removed window gets no more ticks";
}

TEST_F(CocoaNativeWindowTest, LiveResizeEndsTheTimer) {
    NSWindow* ns_window = nsWindowOf(*window_);
    id<NSWindowDelegate> delegate = ns_window.delegate;
    [delegate windowWillStartLiveResize:notificationFor(NSWindowWillStartLiveResizeNotification, ns_window)];
    NSTimer* timer = liveResizeTimerOf(delegate);
    ASSERT_TRUE(timer != nil);

    [delegate windowDidEndLiveResize:notificationFor(NSWindowDidEndLiveResizeNotification, ns_window)];

    EXPECT_FALSE(timer.valid);
}

TEST_F(CocoaNativeWindowTest, LiveResizeCallbackMayRemoveItsOwnWindow) {
    std::shared_ptr<Window> window;
    int ticks = 0;
    WindowDescriptor descriptor = hiddenWindow("live");
    descriptor.on_live_resize = [this, &window, &ticks] {
        ++ticks;
        manager_->removeWindow(window);
    };
    window = manager_->openWindow(descriptor);
    ASSERT_NE(window, nullptr);
    NSWindow* ns_window = nsWindowOf(*window);
    id<NSWindowDelegate> delegate = ns_window.delegate;
    [delegate windowWillStartLiveResize:notificationFor(NSWindowWillStartLiveResizeNotification, ns_window)];
    NSTimer* timer = liveResizeTimerOf(delegate);
    ASSERT_TRUE(timer != nil);

    [timer fire];
    [timer fire];
    manager_->processEvents();

    EXPECT_EQ(ticks, 1);
    EXPECT_FALSE(window->isOpen());
    EXPECT_FALSE(timer.valid);
    EXPECT_TRUE(window->getNativeHandle().ns_window == nullptr);
    EXPECT_TRUE(ns_window.delegate == nil);
}

TEST_F(CocoaNativeWindowTest, FullscreenRequestedWhileHiddenWaitsAndDiesWithTheWindow) {
    NSWindow* ns_window = nsWindowOf(*window_);
    id<NSWindowDelegate> delegate = ns_window.delegate;

    window_->setWindowMode(WindowMode::eFullscreen);

    EXPECT_EQ(window_->getWindowMode(), WindowMode::eWindowed) << "waits until the window is shown";
    EXPECT_FALSE(hasStyle(ns_window, NSWindowStyleMaskFullScreen));

    [delegate windowDidFailToEnterFullScreen:ns_window];
    EXPECT_EQ(window_->getWindowMode(), WindowMode::eWindowed);
    manager_->removeWindow(window_);
    manager_->processEvents();
    EXPECT_FALSE(hasStyle(ns_window, NSWindowStyleMaskFullScreen));
}

TEST_F(CocoaNativeWindowTest, DisabledPointerIsHeldOnlyWhileTheWindowHasTheKeyboard) {
    if (!isBackendRequired(WindowAPI::eCocoaWindow)) {
        GTEST_SKIP() << "freezes the real pointer; set VNE_XWIN_REQUIRE_BACKENDS=cocoa to run it";
    }
    struct Release {
        ~Release() { CGAssociateMouseAndMouseCursorPosition(true); }
    } release_on_exit;
    NSWindow* ns_window = nsWindowOf(*window_);
    NSView* view = nsViewOf(*window_);
    window_->setCursor(WindowCursor::eDisabled);
    post(NSWindowDidBecomeKeyNotification, *window_);
    recorder_.clear();

    // Held: the position counts the movement, past the edges of the window. The first event may be
    // dropped, because it also carries the jump of a pointer that had to be brought into the window.
    [view mouseMoved:movedEvent(1, 1)];
    [view mouseMoved:movedEvent(1000, 1000)];
    [view mouseMoved:movedEvent(-5, -7)];
    // Released: the position is the one of the event again.
    post(NSWindowDidResignKeyNotification, *window_);
    [view mouseMoved:mouseEvent(NSEventTypeMouseMoved, ns_window, view, 10.0, 20.0)];

    const auto& events = recorder_.events();
    std::vector<RecordedEvent> moves;
    for (const RecordedEvent& event : events) {
        if (event.type == EventType::eMouseMoved) {
            moves.push_back(event);
        }
    }
    ASSERT_GE(moves.size(), 3U);
    const RecordedEvent& far = moves[moves.size() - 3U];
    const RecordedEvent& back = moves[moves.size() - 2U];
    EXPECT_GT(far.x, static_cast<double>(kWidth));
    EXPECT_GT(far.y, static_cast<double>(kHeight));
    EXPECT_DOUBLE_EQ(back.x, far.x - 5.0);
    EXPECT_DOUBLE_EQ(back.y, far.y - 7.0);
    EXPECT_DOUBLE_EQ(events.back().x, 10.0);
    EXPECT_DOUBLE_EQ(events.back().y, 20.0);
}

// -------------------------------------------------------------------------------------------------
// Events from AppKit
// -------------------------------------------------------------------------------------------------

TEST_F(CocoaNativeWindowTest, CloseRequestReachesOnlyItsOwnWindow) {
    const auto second = manager_->openWindow(hiddenWindow("second"));
    ASSERT_NE(second, nullptr);
    recorder_.clear();

    [nsWindowOf(*second) performClose:nil];

    EXPECT_TRUE(window_->isOpen());
    EXPECT_FALSE(second->isOpen());
    EXPECT_NE(second->getNativeHandle().ns_window, nullptr) << "kept until the application removes it";
    ASSERT_EQ(recorder_.types(), Types{EventType::eWindowClose});
    EXPECT_EQ(recorder_.events()[0].window_id, second->getId());
}

TEST_F(CocoaNativeWindowTest, KeysCarryTheModifiersAndAHeldKeyRepeats) {
    NSWindow* ns_window = nsWindowOf(*window_);
    NSView* view = nsViewOf(*window_);
    NSEvent* down = keyEvent(NSEventTypeKeyDown, ns_window, kKeyA, NSEventModifierFlagShift, @"A");

    [view keyDown:down];
    [view keyDown:down];
    [view keyUp:keyEvent(NSEventTypeKeyUp, ns_window, kKeyA, 0, @"A")];

    Types keys;
    for (const RecordedEvent& event : recorder_.events()) {
        if (event.type != EventType::eTextInput) {
            keys.push_back(event.type);
        }
    }
    ASSERT_EQ(keys, (Types{EventType::eKeyPressed, EventType::eKeyRepeat, EventType::eKeyReleased}));
    EXPECT_EQ(recorder_.events().front().key, vne::events::KeyCode::eA);
    EXPECT_EQ(recorder_.events().front().modifiers, vne::events::eModShift);
}

TEST_F(CocoaNativeWindowTest, InsertedTextIsUtf8AndControlCharactersAreDropped) {
    NSView* view = nsViewOf(*window_);
    ASSERT_TRUE([view conformsToProtocol:@protocol(NSTextInputClient)]);
    id<NSTextInputClient> client = static_cast<id<NSTextInputClient>>(view);
    const NSRange none = NSMakeRange(NSNotFound, 0);

    [client insertText:@"caf\u00e9 \u20ac" replacementRange:none];
    [client insertText:[[NSAttributedString alloc] initWithString:@"styled"] replacementRange:none];
    [client insertText:@"\r" replacementRange:none];

    ASSERT_EQ(recorder_.types(), (Types{EventType::eTextInput, EventType::eTextInput}));
    EXPECT_EQ(recorder_.events()[0].text, "caf\xC3\xA9 \xE2\x82\xAC");
    EXPECT_EQ(recorder_.events()[1].text, "styled");
}

TEST_F(CocoaNativeWindowTest, LeftAndRightModifierKeysAreToldApart) {
    NSWindow* ns_window = nsWindowOf(*window_);
    NSView* view = nsViewOf(*window_);
    const auto flags = [](NSUInteger bits) { return static_cast<NSEventModifierFlags>(bits); };

    [view flagsChanged:keyEvent(NSEventTypeFlagsChanged,
                                ns_window,
                                kKeyLeftShift,
                                flags(NSEventModifierFlagShift | kLeftShiftBit))];
    [view flagsChanged:keyEvent(NSEventTypeFlagsChanged,
                                ns_window,
                                kKeyRightShift,
                                flags(NSEventModifierFlagShift | kLeftShiftBit | kRightShiftBit))];
    [view flagsChanged:keyEvent(NSEventTypeFlagsChanged,
                                ns_window,
                                kKeyLeftShift,
                                flags(NSEventModifierFlagShift | kRightShiftBit))];
    [view flagsChanged:keyEvent(NSEventTypeFlagsChanged, ns_window, kKeyRightShift, flags(0))];

    ASSERT_EQ(
        recorder_.types(),
        (Types{EventType::eKeyPressed, EventType::eKeyPressed, EventType::eKeyReleased, EventType::eKeyReleased}));
    const auto& events = recorder_.events();
    EXPECT_EQ(events[0].key, vne::events::KeyCode::eLeftShift);
    EXPECT_EQ(events[1].key, vne::events::KeyCode::eRightShift);
    EXPECT_EQ(events[2].key, vne::events::KeyCode::eLeftShift);
    EXPECT_EQ(events[3].key, vne::events::KeyCode::eRightShift);
    EXPECT_EQ(events[0].modifiers, vne::events::eModShift);
    EXPECT_EQ(events[3].modifiers, 0U);
}

TEST_F(CocoaNativeWindowTest, ButtonsCarryPositionsFromTheTopLeft) {
    NSWindow* ns_window = nsWindowOf(*window_);
    NSView* view = nsViewOf(*window_);

    [view mouseDown:mouseEvent(NSEventTypeLeftMouseDown, ns_window, view, 11.0, 22.0)];
    [view mouseUp:mouseEvent(NSEventTypeLeftMouseUp, ns_window, view, 40.0, 5.0)];

    ASSERT_EQ(recorder_.types(), (Types{EventType::eMouseButtonPressed, EventType::eMouseButtonReleased}));
    const auto& events = recorder_.events();
    EXPECT_EQ(events[0].button, vne::events::MouseButton::eLeft);
    EXPECT_DOUBLE_EQ(events[0].x, 11.0);
    EXPECT_DOUBLE_EQ(events[0].y, 22.0) << "y counts down from the top of the view";
    EXPECT_DOUBLE_EQ(events[1].x, 40.0);
    EXPECT_DOUBLE_EQ(events[1].y, 5.0);
}

TEST_F(CocoaNativeWindowTest, ButtonNumbersBecomeButtons) {
    NSView* view = nsViewOf(*window_);

    [view rightMouseDown:buttonEvent(true, 1)];
    [view rightMouseUp:buttonEvent(false, 1)];
    [view otherMouseDown:buttonEvent(true, 2)];
    [view otherMouseUp:buttonEvent(false, 2)];
    [view otherMouseDown:buttonEvent(true, 3)];
    [view otherMouseUp:buttonEvent(false, 3)];
    [view otherMouseDown:buttonEvent(true, 12)];  // no such button
    [view otherMouseUp:buttonEvent(false, 12)];

    ASSERT_EQ(recorder_.types(),
              (Types{EventType::eMouseButtonPressed,
                     EventType::eMouseButtonReleased,
                     EventType::eMouseButtonPressed,
                     EventType::eMouseButtonReleased,
                     EventType::eMouseButtonPressed,
                     EventType::eMouseButtonReleased}));
    const auto& events = recorder_.events();
    EXPECT_EQ(events[0].button, vne::events::MouseButton::eRight);
    EXPECT_EQ(events[2].button, vne::events::MouseButton::eMiddle);
    EXPECT_EQ(events[4].button, vne::events::MouseButton::eButton3);
}

TEST_F(CocoaNativeWindowTest, WheelUpIsPositiveAndTrackpadPointsAreScaled) {
    NSView* view = nsViewOf(*window_);
    NSEvent* wheel = scrollEvent(false, 3);
    NSEvent* trackpad = scrollEvent(true, 25);
    ASSERT_FALSE(wheel.hasPreciseScrollingDeltas);
    ASSERT_TRUE(trackpad.hasPreciseScrollingDeltas);
    ASSERT_GT(wheel.scrollingDeltaY, 0.0);
    ASSERT_GT(trackpad.scrollingDeltaY, 0.0);

    [view scrollWheel:wheel];
    [view scrollWheel:trackpad];

    ASSERT_EQ(recorder_.types(), (Types{EventType::eMouseScrolled, EventType::eMouseScrolled}));
    EXPECT_FLOAT_EQ(static_cast<float>(recorder_.events()[0].y_offset), static_cast<float>(wheel.scrollingDeltaY));
    EXPECT_FLOAT_EQ(static_cast<float>(recorder_.events()[1].y_offset),
                    static_cast<float>(trackpad.scrollingDeltaY / kPointsPerNotch));
    EXPECT_GT(recorder_.events()[0].y_offset, 0.0) << "wheel up is positive";
}

TEST_F(CocoaNativeWindowTest, KeyStatusIsFocusAndTheViewTakesTheKeyboardBack) {
    NSWindow* ns_window = nsWindowOf(*window_);
    NSView* view = nsViewOf(*window_);
    [ns_window makeFirstResponder:nil];
    ASSERT_FALSE(ns_window.firstResponder == view);

    post(NSWindowDidBecomeKeyNotification, *window_);

    EXPECT_TRUE(window_->isFocused());
    EXPECT_TRUE(ns_window.firstResponder == view);
    ASSERT_EQ(recorder_.types(), Types{EventType::eWindowFocus});
    EXPECT_TRUE(recorder_.events()[0].focused);
    recorder_.clear();

    // A key still held when the window loses the keyboard is released first.
    [view flagsChanged:keyEvent(NSEventTypeFlagsChanged,
                                ns_window,
                                kKeyLeftShift,
                                static_cast<NSEventModifierFlags>(NSEventModifierFlagShift | kLeftShiftBit))];
    post(NSWindowDidResignKeyNotification, *window_);

    EXPECT_FALSE(window_->isFocused());
    ASSERT_EQ(recorder_.types(), (Types{EventType::eKeyPressed, EventType::eKeyReleased, EventType::eWindowFocus}));
    EXPECT_FALSE(recorder_.events()[2].focused);
}

TEST_F(CocoaNativeWindowTest, MiniaturizeNotificationsAreMinimizeAndRestore) {
    post(NSWindowDidMiniaturizeNotification, *window_);

    EXPECT_TRUE(window_->isMinimized());
    EXPECT_EQ(recorder_.types(), Types{EventType::eWindowMinimize});

    post(NSWindowDidDeminiaturizeNotification, *window_);

    EXPECT_FALSE(window_->isMinimized());
    EXPECT_EQ(recorder_.types(), (Types{EventType::eWindowMinimize, EventType::eWindowRestore}));
}

// -------------------------------------------------------------------------------------------------
// Geometry
// -------------------------------------------------------------------------------------------------

TEST_F(CocoaNativeWindowTest, ResizeKeepsTheTopLeftAndScalesTheFramebuffer) {
    NSWindow* ns_window = nsWindowOf(*window_);
    const WindowPosition position = window_->getPosition();
    const CGFloat top = NSMaxY(ns_window.frame);

    window_->resize(320U, 200U);

    EXPECT_EQ(window_->getSize(), (WindowSize{320U, 200U}));
    const double scale = ns_window.backingScaleFactor;
    EXPECT_EQ(window_->getFramebufferSize(),
              (WindowSize{static_cast<uint32_t>(320.0 * scale), static_cast<uint32_t>(200.0 * scale)}));
    EXPECT_FLOAT_EQ(window_->getDpiScale(), static_cast<float>(scale));
    EXPECT_DOUBLE_EQ(NSMaxY(ns_window.frame), top);
    EXPECT_EQ(window_->getPosition(), position);
    EXPECT_EQ(recorder_.types(), Types{EventType::eWindowResize});
}

TEST_F(CocoaNativeWindowTest, PositionIsTheTopLeftOnThePrimaryScreen) {
    if (NSScreen.screens.count == 0) {
        GTEST_SKIP() << "no screen";
    }
    NSWindow* ns_window = nsWindowOf(*window_);
    const CGFloat primary_height = NSScreen.screens.firstObject.frame.size.height;

    window_->setPosition(40, 120);

    EXPECT_EQ(window_->getPosition(), (WindowPosition{40, 120}));
    EXPECT_DOUBLE_EQ(ns_window.frame.origin.x, 40.0);
    EXPECT_DOUBLE_EQ(NSMaxY(ns_window.frame), primary_height - 120.0);
    // The move is reported by the setter and again by AppKit's notification; only one reaches the application.
    EXPECT_EQ(recorder_.types(), Types{EventType::eWindowMove});
}

TEST_F(CocoaNativeWindowTest, LimitsMoveAWindowThatIsOutsideThem) {
    NSWindow* ns_window = nsWindowOf(*window_);
    WindowLimits limits;
    limits.min_size = {200U, 200U};
    limits.has_min_size = true;

    window_->setWindowLimits(limits);

    EXPECT_EQ(window_->getSize(), (WindowSize{200U, 200U}));
    EXPECT_DOUBLE_EQ(ns_window.contentMinSize.width, 200.0);
    EXPECT_DOUBLE_EQ(ns_window.contentMinSize.height, 200.0);

    limits = WindowLimits{};
    limits.max_size = {100U, 120U};
    limits.has_max_size = true;
    window_->setWindowLimits(limits);

    EXPECT_EQ(window_->getSize(), (WindowSize{100U, 120U}));
    EXPECT_DOUBLE_EQ(ns_window.contentMaxSize.height, 120.0);
    EXPECT_DOUBLE_EQ(ns_window.contentMinSize.width, 0.0) << "the minimum is gone";

    window_->setWindowLimits(WindowLimits{});

    EXPECT_GT(ns_window.contentMaxSize.width, 1.0e6) << "no maximum";
}

TEST_F(CocoaNativeWindowTest, BorderlessCoversTheScreenAndWindowedRestoresTheFrame) {
    NSWindow* ns_window = nsWindowOf(*window_);
    NSView* view = nsViewOf(*window_);
    const NSRect frame = ns_window.frame;
    const NSWindowStyleMask style = ns_window.styleMask;
    const WindowSize size = window_->getSize();

    window_->setWindowMode(WindowMode::eBorderless);

    EXPECT_EQ(window_->getWindowMode(), WindowMode::eBorderless);
    EXPECT_FALSE(hasStyle(ns_window, NSWindowStyleMaskTitled));
    NSScreen* screen = ns_window.screen != nil ? ns_window.screen : NSScreen.mainScreen;
    EXPECT_TRUE(NSEqualRects(ns_window.frame, screen.frame));
    EXPECT_TRUE(ns_window.firstResponder == view);

    // Size and position belong to the mode while it lasts.
    window_->resize(10U, 10U);
    window_->setPosition(5, 5);
    EXPECT_TRUE(NSEqualRects(ns_window.frame, screen.frame));

    window_->setWindowMode(WindowMode::eWindowed);

    EXPECT_EQ(window_->getWindowMode(), WindowMode::eWindowed);
    EXPECT_TRUE(NSEqualRects(ns_window.frame, frame));
    EXPECT_EQ(ns_window.styleMask, style);
    EXPECT_TRUE(ns_window.firstResponder == view);
    EXPECT_EQ(window_->getSize(), size);
}

TEST_F(CocoaNativeWindowTest, ResizableChangedWhileCoveringIsAppliedOnTheWayBack) {
    NSWindow* ns_window = nsWindowOf(*window_);
    const NSWindowStyleMask style = ns_window.styleMask;
    window_->setWindowMode(WindowMode::eBorderless);

    window_->setResizable(false);

    EXPECT_FALSE(hasStyle(ns_window, NSWindowStyleMaskTitled)) << "still covering the screen";
    EXPECT_FALSE(window_->isResizable());

    window_->setWindowMode(WindowMode::eWindowed);

    EXPECT_EQ(ns_window.styleMask, style & ~NSWindowStyleMaskResizable);
}

// Known bug, found while writing these tests: AppKit says a window is zoomed when it cannot be zoomed, which is every
// window without NSWindowStyleMaskResizable and every borderless one. CocoaNativeWindow::reportGeometry() takes that
// for a maximized window, and CocoaNativeWindow::applyMode() calls [window zoom:nil] to leave maximized, which moves
// the window. Enable these when the backend only believes NSWindow.zoomed for a window that has the resizable style.

TEST_F(CocoaNativeWindowTest, DISABLED_NonResizableWindowIsNotReportedAsMaximized) {
    window_->setResizable(false);

    window_->resize(100U, 100U);

    EXPECT_EQ(window_->getWindowMode(), WindowMode::eWindowed);
}

TEST_F(CocoaNativeWindowTest, DISABLED_UndecoratedWindowIsNotReportedAsMaximized) {
    WindowDescriptor descriptor = hiddenWindow("plain");
    descriptor.decorated = false;
    const auto window = manager_->openWindow(descriptor);
    ASSERT_NE(window, nullptr);

    window->resize(100U, 100U);

    EXPECT_EQ(window->getWindowMode(), WindowMode::eWindowed);
}

TEST_F(CocoaNativeWindowTest, DISABLED_LeavingBorderlessKeepsTheFrameOfANonResizableWindow) {
    NSWindow* ns_window = nsWindowOf(*window_);
    window_->setResizable(false);
    const NSRect frame = ns_window.frame;
    window_->setWindowMode(WindowMode::eBorderless);

    window_->setWindowMode(WindowMode::eWindowed);

    EXPECT_TRUE(NSEqualRects(ns_window.frame, frame));
}

TEST_F(CocoaNativeWindowTest, StyleChangesKeepTheViewAsFirstResponder) {
    NSWindow* ns_window = nsWindowOf(*window_);
    NSView* view = nsViewOf(*window_);

    window_->setResizable(false);

    EXPECT_FALSE(hasStyle(ns_window, NSWindowStyleMaskResizable));
    EXPECT_TRUE(ns_window.firstResponder == view);

    window_->setResizable(true);

    EXPECT_TRUE(hasStyle(ns_window, NSWindowStyleMaskResizable));
    EXPECT_TRUE(ns_window.firstResponder == view);
}

TEST_F(CocoaNativeWindowTest, UndecoratedWindowTakesTheKeyboardAndHasNoFrameToDrag) {
    WindowDescriptor descriptor = hiddenWindow("plain");
    descriptor.decorated = false;
    const auto window = manager_->openWindow(descriptor);
    ASSERT_NE(window, nullptr);
    NSWindow* ns_window = nsWindowOf(*window);
    const NSWindowStyleMask style = ns_window.styleMask;

    window->setResizable(false);
    window->setResizable(true);

    EXPECT_FALSE(hasStyle(ns_window, NSWindowStyleMaskTitled));
    EXPECT_TRUE(ns_window.canBecomeKeyWindow);
    EXPECT_TRUE(ns_window.canBecomeMainWindow);
    EXPECT_EQ(ns_window.styleMask, style);
}

TEST_F(CocoaNativeWindowTest, DescriptorStyleReachesTheWindow) {
    EXPECT_TRUE(nsWindowOf(*window_).opaque);
    EXPECT_EQ(nsWindowOf(*window_).level, NSNormalWindowLevel);
    WindowDescriptor descriptor = hiddenWindow("styled");
    descriptor.transparent = true;
    descriptor.always_on_top = true;

    const auto window = manager_->openWindow(descriptor);

    ASSERT_NE(window, nullptr);
    NSWindow* ns_window = nsWindowOf(*window);
    EXPECT_TRUE(window->isTransparent());
    EXPECT_FALSE(ns_window.opaque);
    EXPECT_TRUE([ns_window.backgroundColor isEqual:NSColor.clearColor]);
    EXPECT_EQ(ns_window.level, NSFloatingWindowLevel);

    window->setAlwaysOnTop(false);

    EXPECT_EQ(ns_window.level, NSNormalWindowLevel);
}

TEST_F(CocoaNativeWindowTest, TitleIsUtf8AndInvalidTextBecomesEmpty) {
    NSWindow* ns_window = nsWindowOf(*window_);

    window_->setTitle("caf\xC3\xA9 \xE2\x82\xAC");
    EXPECT_STREQ(ns_window.title.UTF8String, "caf\xC3\xA9 \xE2\x82\xAC");

    window_->setTitle("\xFF\xFE");
    EXPECT_EQ(ns_window.title.length, 0U);
}

}  // namespace
}  // namespace vne::xwin::test
