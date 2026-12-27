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

#include "common/null_backend.h"

#include <gtest/gtest.h>

namespace vne::xwin::test {
namespace {

using vne::events::EventType;

class NullNativeWindowTest : public NullBackendTest {
   protected:
    void SetUp() override {
        ASSERT_NO_FATAL_FAILURE(NullBackendTest::SetUp());
        window_ = manager_->openWindow("test", 100U, 50U);
        ASSERT_NE(window_, nullptr);
    }

    std::shared_ptr<Window> window_;
};

TEST_F(NullNativeWindowTest, NativeHandleFieldsAreDefaulted) {
    const NativeWindowHandle handle = window_->getNativeHandle();
    EXPECT_EQ(handle.api, WindowAPI::eNullWindow);
    EXPECT_EQ(handle.hwnd, nullptr);
    EXPECT_EQ(handle.ns_view, nullptr);
    EXPECT_EQ(handle.ns_window, nullptr);
    EXPECT_EQ(handle.ca_layer, nullptr);
    EXPECT_EQ(handle.ui_view, nullptr);
    EXPECT_EQ(handle.ui_window, nullptr);
    EXPECT_EQ(handle.x11_display, nullptr);
    EXPECT_EQ(handle.xcb_connection, nullptr);
    EXPECT_EQ(handle.wl_display, nullptr);
    EXPECT_EQ(handle.wl_surface, nullptr);
    EXPECT_EQ(handle.a_native_window, nullptr);
    EXPECT_EQ(handle.canvas_id, nullptr);
    EXPECT_EQ(handle.x11_window_id, 0U);
    EXPECT_EQ(handle.xcb_window_id, 0U);
}

TEST_F(NullNativeWindowTest, FramebufferMatchesTheWindowSize) {
    EXPECT_FLOAT_EQ(window_->getDpiScale(), 1.0F);
    EXPECT_EQ(window_->getSize(), (WindowSize{100U, 50U}));
    EXPECT_EQ(window_->getFramebufferSize(), (WindowSize{100U, 50U}));

    window_->resize(200U, 40U);

    EXPECT_EQ(window_->getSize(), (WindowSize{200U, 40U}));
    EXPECT_EQ(window_->getFramebufferSize(), (WindowSize{200U, 40U}));
}

TEST_F(NullNativeWindowTest, EveryModeIsReportedBack) {
    EXPECT_EQ(window_->getWindowMode(), WindowMode::eWindowed);
    for (const WindowMode mode :
         {WindowMode::eFullscreen, WindowMode::eBorderless, WindowMode::eMaximized, WindowMode::eWindowed}) {
        window_->setWindowMode(mode);
        EXPECT_EQ(window_->getWindowMode(), mode);
        EXPECT_EQ(window_->isFullscreen(), mode == WindowMode::eFullscreen);
    }
}

TEST_F(NullNativeWindowTest, MinimizeAndRestoreAreReportedBack) {
    window_->minimize();
    EXPECT_TRUE(window_->isMinimized());
    window_->restore();
    EXPECT_FALSE(window_->isMinimized());
    EXPECT_EQ(recorder_.types(), (std::vector<EventType>{EventType::eWindowMinimize, EventType::eWindowRestore}));
}

TEST_F(NullNativeWindowTest, MoveIsReportedBack) {
    window_->setPosition(-5, 12);
    EXPECT_EQ(window_->getPosition(), (WindowPosition{-5, 12}));
}

}  // namespace
}  // namespace vne::xwin::test
