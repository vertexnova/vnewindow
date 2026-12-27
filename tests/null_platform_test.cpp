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

class NullPlatformTest : public NullBackendTest {};

TEST_F(NullPlatformTest, ReportsNoMonitors) {
    EXPECT_FALSE(manager_->getCapabilities().monitors);
    EXPECT_TRUE(manager_->getMonitors().empty());
}

TEST_F(NullPlatformTest, ProcessEventsEmitsNothing) {
    ASSERT_NE(manager_->openWindow("quiet", 16U, 16U), nullptr);
    manager_->processEvents();
    // No native event source: it must stay silent rather than synthesize.
    EXPECT_TRUE(recorder_.events().empty());
}

TEST_F(NullPlatformTest, OnlyOneWindowHasFocus) {
    const auto a = manager_->openWindow("a", 16U, 16U);
    const auto b = manager_->openWindow("b", 16U, 16U);
    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);

    manager_->focusWindow(a);
    manager_->focusWindow(b);

    EXPECT_FALSE(a->isFocused());
    EXPECT_TRUE(b->isFocused());
    EXPECT_EQ(manager_->getFocusedWindow(), b);

    manager_->removeWindow(b);
    manager_->focusWindow(a);
    EXPECT_EQ(manager_->getFocusedWindow(), a);
}

TEST_F(NullPlatformTest, ClipboardRoundTrips) {
    EXPECT_TRUE(manager_->getClipboardText().empty());
    manager_->setClipboardText("hello");
    EXPECT_EQ(manager_->getClipboardText(), "hello");
}

}  // namespace
}  // namespace vne::xwin::test
