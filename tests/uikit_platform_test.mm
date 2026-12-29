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

/* Tests of the UIKit platform: application lifecycle notifications and the screen. Run in the iOS Simulator. */

#include "common/event_recorder.h"
#include "common/native_backend.h"

#include <gtest/gtest.h>

#include <memory>
#include <vector>

#import <TargetConditionals.h>
#import <UIKit/UIKit.h>

namespace vne::xwin::test {
namespace {

using vne::events::EventType;
using Types = std::vector<EventType>;

/** The observers are on the main queue; a post from the main thread is delivered before it returns. */
void post(NSNotificationName name) {
    [NSNotificationCenter.defaultCenter postNotificationName:name object:nil];
}

class UIKitPlatformTest : public NativeBackendTest {
   protected:
    void SetUp() override { connect(WindowAPI::eIosUikitWindow); }

    EventRecorder recorder_;
};

TEST_F(UIKitPlatformTest, LifecycleNotificationsBecomeApplicationEvents) {
    post(UIApplicationDidEnterBackgroundNotification);
    post(UIApplicationWillEnterForegroundNotification);
    post(UIApplicationDidReceiveMemoryWarningNotification);

    EXPECT_EQ(recorder_.types(),
              (Types{EventType::eApplicationPause, EventType::eApplicationResume, EventType::eApplicationLowMemory}));
}

TEST_F(UIKitPlatformTest, ObserversEndWithTheManager) {
    manager_.reset();
    recorder_.clear();

    post(UIApplicationDidEnterBackgroundNotification);
    post(UIApplicationDidReceiveMemoryWarningNotification);

    EXPECT_TRUE(recorder_.events().empty());
}

TEST_F(UIKitPlatformTest, ReconnectingDoesNotLeaveTheFirstObserversBehind) {
    manager_.reset();
    manager_ = WindowFactory::createWindowManager(WindowAPI::eIosUikitWindow);
    ASSERT_NE(manager_, nullptr) << WindowFactory::getLastError();
    recorder_.clear();

    post(UIApplicationDidEnterBackgroundNotification);

    EXPECT_EQ(recorder_.types(), Types{EventType::eApplicationPause});
}

TEST_F(UIKitPlatformTest, ReportsOnePrimaryMonitorTheSizeOfTheScreen) {
    const auto monitors = manager_->getMonitors();
#if defined(TARGET_OS_VISION) && TARGET_OS_VISION
    // visionOS has no screen to describe.
    EXPECT_TRUE(monitors.empty());
    return;
#endif
    ASSERT_EQ(monitors.size(), 1U);
    EXPECT_TRUE(monitors[0].is_primary);
    EXPECT_EQ(monitors[0].bounds.size.width, static_cast<uint32_t>(UIScreen.mainScreen.bounds.size.width));
    EXPECT_EQ(monitors[0].bounds.size.height, static_cast<uint32_t>(UIScreen.mainScreen.bounds.size.height));
    EXPECT_FLOAT_EQ(monitors[0].dpi_scale, static_cast<float>(UIScreen.mainScreen.scale));
}

}  // namespace
}  // namespace vne::xwin::test
