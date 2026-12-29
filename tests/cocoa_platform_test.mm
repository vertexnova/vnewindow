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

#include "common/native_backend.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <thread>

#import <AppKit/AppKit.h>

namespace vne::xwin::test {
namespace {

class CocoaPlatformTest : public NativeBackendTest {
   protected:
    void SetUp() override { connect(WindowAPI::eCocoaWindow); }
};

TEST_F(CocoaPlatformTest, ConnectingOffTheMainThreadFails) {
    std::shared_ptr<WindowManager> other;
    std::string error;

    // The error of the factory belongs to the thread that asked.
    std::thread worker([&] {
        other = WindowFactory::createWindowManager(WindowAPI::eCocoaWindow);
        error = WindowFactory::getLastError();
    });
    worker.join();

    EXPECT_EQ(other, nullptr);
    EXPECT_NE(error.find("main thread"), std::string::npos) << error;
}

TEST_F(CocoaPlatformTest, FirstMonitorIsThePrimaryOneAtTheOrigin) {
    if (NSScreen.screens.count == 0) {
        GTEST_SKIP() << "no screen";
    }

    const auto monitors = manager_->getMonitors();

    ASSERT_EQ(monitors.size(), NSScreen.screens.count);
    EXPECT_EQ(monitors[0].bounds.position.x, 0);
    EXPECT_EQ(monitors[0].bounds.position.y, 0);
    for (std::size_t i = 0; i < monitors.size(); ++i) {
        EXPECT_EQ(monitors[i].is_primary, i == 0U);
        EXPECT_LE(monitors[i].work_area.size.width, monitors[i].bounds.size.width);
        EXPECT_LE(monitors[i].work_area.size.height, monitors[i].bounds.size.height);
        EXPECT_GE(monitors[i].work_area.position.x, monitors[i].bounds.position.x);
        EXPECT_GE(monitors[i].work_area.position.y, monitors[i].bounds.position.y);
    }
}

TEST_F(CocoaPlatformTest, ClipboardKeepsUtf8) {
    if (!isBackendRequired(WindowAPI::eCocoaWindow)) {
        GTEST_SKIP() << "would overwrite the user's clipboard; set VNE_XWIN_REQUIRE_BACKENDS=cocoa to run it";
    }
    const std::string text = "caf\xC3\xA9 \xE2\x82\xAC";

    manager_->setClipboardText(text);

    EXPECT_EQ(manager_->getClipboardText(), text);
}

TEST_F(CocoaPlatformTest, TextThatIsNotUtf8LeavesTheClipboardEmpty) {
    if (!isBackendRequired(WindowAPI::eCocoaWindow)) {
        GTEST_SKIP() << "would overwrite the user's clipboard; set VNE_XWIN_REQUIRE_BACKENDS=cocoa to run it";
    }
    manager_->setClipboardText("kept");

    manager_->setClipboardText("\xFF\xFE");

    EXPECT_TRUE(manager_->getClipboardText().empty());
}

}  // namespace
}  // namespace vne::xwin::test
