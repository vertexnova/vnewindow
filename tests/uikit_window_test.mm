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

/* White-box tests of the UIKit backend, run in the iOS Simulator by tests/uikit/uikit_test_main.mm. The view keeps a
 * raw pointer back to the C++ window, so most tests keep the Objective-C objects alive past the C++ window and show
 * that they no longer reach it. The objects are reached through the native handle and the Objective-C runtime only;
 * every peek is guarded with respondsToSelector:, so a renamed member fails a test and does not crash it. */

#include "common/event_recorder.h"
#include "common/native_backend.h"

#include <gtest/gtest.h>

#include <memory>
#include <vector>

#import <QuartzCore/CAMetalLayer.h>
#import <UIKit/UIKit.h>

/** Members of the backend's view. Declared only; the backend implements them. */
@interface UIView (VneXWinTestPeek)
- (void*)xwin;
- (void)notifyFocus:(BOOL)focused;
- (void)reportGeometry;
@end

namespace vne::xwin::test {
namespace {

using vne::events::EventType;
using Types = std::vector<EventType>;

UIWindow* uiWindowOf(const Window& window) {
    return (__bridge UIWindow*)window.getNativeHandle().ui_window;
}

UIView* uiViewOf(const Window& window) {
    return (__bridge UIView*)window.getNativeHandle().ui_view;
}

bool canPeek(UIView* view) {
    const bool ok = [view respondsToSelector:@selector(xwin)] && [view respondsToSelector:@selector(notifyFocus:)] &&
                    [view respondsToSelector:@selector(reportGeometry)];
    if (!ok) {
        ADD_FAILURE() << "the backend view lost xwin, notifyFocus: or reportGeometry";
    }
    return ok;
}

/**
 * Returns once everything already queued on the main queue has run. A notification observer registered on the main
 * queue is delivered there, behind this marker, so after it the observers have acted.
 */
void drainMainQueue() {
    __block bool is_reached = false;
    [NSOperationQueue.mainQueue addOperationWithBlock:^{
      is_reached = true;
    }];
    while (!is_reached) {
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.01, true);
    }
}

class UIKitNativeWindowTest : public NativeBackendTest {
   protected:
    void SetUp() override {
        connect(WindowAPI::eIosUikitWindow);
        if (IsSkipped() || HasFatalFailure()) {
            return;
        }
        window_ = manager_->openWindow(hiddenWindow());
        ASSERT_NE(window_, nullptr) << WindowFactory::getLastError();
        manager_->processEvents();
        recorder_.clear();
    }

    EventRecorder recorder_;
    std::shared_ptr<Window> window_;
};

TEST_F(UIKitNativeWindowTest, HandleCarriesTheMetalLayerAndIsClearedOnClose) {
    const NativeWindowHandle handle = window_->getNativeHandle();

    ASSERT_NE(handle.ui_view, nullptr);
    ASSERT_NE(handle.ui_window, nullptr);
    UIView* view = uiViewOf(*window_);
    EXPECT_TRUE([view.layer isKindOfClass:[CAMetalLayer class]]);
    EXPECT_EQ(handle.ca_layer, (__bridge void*)view.layer);
    EXPECT_EQ(window_->getWindowMode(), WindowMode::eFullscreen);
    EXPECT_TRUE(uiWindowOf(*window_).rootViewController.view == view);

    window_->close();

    EXPECT_EQ(window_->getNativeHandle().ui_view, nullptr);
    EXPECT_EQ(window_->getNativeHandle().ui_window, nullptr);
    EXPECT_EQ(window_->getNativeHandle().ca_layer, nullptr);
}

TEST_F(UIKitNativeWindowTest, RetainedViewIsDeafAfterTheWindowIsRemoved) {
    UIView* view = uiViewOf(*window_);
    ASSERT_TRUE(canPeek(view));
    ASSERT_NE([view xwin], nullptr);

    manager_->removeWindow(window_);
    manager_->processEvents();
    recorder_.clear();

    ASSERT_EQ([view xwin], nullptr);
    [view notifyFocus:YES];
    [view notifyFocus:NO];
    [view reportGeometry];
    [view layoutSubviews];
    [view safeAreaInsetsDidChange];
    [view touchesBegan:[NSSet set] withEvent:nil];
    [view touchesEnded:[NSSet set] withEvent:nil];
    EXPECT_TRUE(recorder_.events().empty());
}

TEST_F(UIKitNativeWindowTest, ManagerDestroyedWhileTheApplicationHoldsTheView) {
    UIView* view = uiViewOf(*window_);
    ASSERT_TRUE(canPeek(view));

    manager_.reset();
    recorder_.clear();

    ASSERT_EQ([view xwin], nullptr);
    [view notifyFocus:YES];
    [view layoutSubviews];
    window_->resize(100U, 100U);
    window_->setTitle("late");
    window_->show();
    window_->close();
    EXPECT_TRUE(recorder_.events().empty());
}

TEST_F(UIKitNativeWindowTest, RemovedWindowIsHiddenAndLetGoOfItsView) {
    // UIKit keeps a window that was on screen alive for as long as it likes (a plain UIWindow behaves the same), so
    // freeing cannot be asserted here. What the backend owes is that nothing reachable from the application shows
    // or drives the window any more.
    UIWindow* ui_window = uiWindowOf(*window_);
    UIView* view = uiViewOf(*window_);
    ASSERT_TRUE(view.window == ui_window);

    manager_->removeWindow(window_);
    manager_->processEvents();

    EXPECT_TRUE(ui_window.hidden);
    EXPECT_TRUE(ui_window.rootViewController == nil);
    EXPECT_TRUE(view.superview == nil);
}

TEST_F(UIKitNativeWindowTest, BecomeActiveTakesTheKeyboardOnlyWhileTheWindowLives) {
    UIView* view = uiViewOf(*window_);
    [view resignFirstResponder];
    ASSERT_FALSE(view.isFirstResponder);

    // Positive control: a live view listens, so the notification makes it the first responder again.
    [NSNotificationCenter.defaultCenter postNotificationName:UIApplicationDidBecomeActiveNotification object:nil];
    drainMainQueue();
    EXPECT_TRUE(view.isFirstResponder);

    manager_->removeWindow(window_);
    manager_->processEvents();
    [view resignFirstResponder];
    recorder_.clear();

    [NSNotificationCenter.defaultCenter postNotificationName:UIApplicationDidBecomeActiveNotification object:nil];
    drainMainQueue();

    EXPECT_FALSE(view.isFirstResponder) << "a removed window still answers to the application";
    EXPECT_TRUE(recorder_.events().empty());
}

TEST_F(UIKitNativeWindowTest, KeyWindowChangeAfterRemovalIsHarmless) {
    UIWindow* ui_window = uiWindowOf(*window_);
    manager_->removeWindow(window_);
    manager_->processEvents();
    recorder_.clear();

    // UIKit may still tell a hidden window it lost or got the key; there is no view to tell anyone.
    [ui_window resignKeyWindow];
    [ui_window becomeKeyWindow];

    EXPECT_TRUE(recorder_.events().empty());
}

TEST_F(UIKitNativeWindowTest, KeyWindowChangesAreFocusEvents) {
    UIWindow* ui_window = uiWindowOf(*window_);

    // The window is focused from the start, so losing the key comes first; a repeated notice says nothing new.
    [ui_window resignKeyWindow];
    [ui_window resignKeyWindow];
    [ui_window becomeKeyWindow];

    const auto& events = recorder_.events();
    ASSERT_EQ(events.size(), 2U);
    EXPECT_EQ(events[0].type, EventType::eWindowFocus);
    EXPECT_FALSE(events[0].focused);
    EXPECT_EQ(events[1].type, EventType::eWindowFocus);
    EXPECT_TRUE(events[1].focused);
    EXPECT_EQ(events[0].window_id, window_->getId());
}

TEST_F(UIKitNativeWindowTest, ViewSizeChangesBecomeResizeEvents) {
    UIView* view = uiViewOf(*window_);
    ASSERT_TRUE(canPeek(view));
    const CGRect before = view.bounds;
    const CGFloat scale = view.traitCollection.displayScale > 0.0 ? view.traitCollection.displayScale : 1.0;

    // A window that rotates or a scene that is resized lays the root view out again. The view is the root view, so
    // its frame follows the window and a frame set on the view alone is overwritten; drive the window.
    uiWindowOf(*window_).frame = CGRectMake(0, 0, before.size.width / 2, before.size.height / 2);
    [uiWindowOf(*window_) layoutIfNeeded];
    [view layoutSubviews];
    manager_->processEvents();

    const auto& events = recorder_.events();
    ASSERT_FALSE(events.empty());
    const RecordedEvent& last = events.back();
    EXPECT_EQ(last.type, EventType::eWindowResize);
    EXPECT_EQ(last.width, static_cast<uint32_t>(view.bounds.size.width));
    EXPECT_EQ(last.height, static_cast<uint32_t>(view.bounds.size.height));
    EXPECT_EQ(window_->getFramebufferWidth(), static_cast<uint32_t>(view.bounds.size.width * scale));
}

TEST_F(UIKitNativeWindowTest, SafeAreaChangeIsReported) {
    UIWindow* ui_window = uiWindowOf(*window_);
    UIViewController* controller = ui_window.rootViewController;
    ASSERT_TRUE(controller != nil);

    controller.additionalSafeAreaInsets = UIEdgeInsetsMake(10.0, 20.0, 30.0, 40.0);
    [ui_window layoutIfNeeded];
    [uiViewOf(*window_) safeAreaInsetsDidChange];
    manager_->processEvents();

    bool seen = false;
    for (const RecordedEvent& event : recorder_.events()) {
        if (event.type == EventType::eWindowSafeAreaChanged) {
            seen = true;
            EXPECT_GE(event.insets[0], 10.0F);
            EXPECT_GE(event.insets[1], 20.0F);
            EXPECT_GE(event.insets[2], 30.0F);
            EXPECT_GE(event.insets[3], 40.0F);
        }
    }
    EXPECT_TRUE(seen);
}

TEST_F(UIKitNativeWindowTest, SecondWindowIsRefusedUntilTheFirstIsRemoved) {
    ASSERT_FALSE(manager_->getCapabilities().multiple_windows);

    EXPECT_EQ(manager_->openWindow(hiddenWindow("second")), nullptr);
    EXPECT_FALSE(WindowFactory::getLastError().empty());

    manager_->removeWindow(window_);
    manager_->processEvents();
    const auto again = manager_->openWindow(hiddenWindow("again"));
    ASSERT_NE(again, nullptr) << WindowFactory::getLastError();
    EXPECT_NE(again->getNativeHandle().ui_view, nullptr);
}

}  // namespace
}  // namespace vne::xwin::test
