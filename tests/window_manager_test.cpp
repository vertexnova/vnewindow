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

#include <vector>

namespace vne::xwin::test {
namespace {

using vne::events::EventType;

class WindowManagerTest : public NullBackendTest {};

TEST_F(WindowManagerTest, WindowIdsAreValidUniqueAndNeverReused) {
    const auto a = manager_->openWindow("a", 16U, 16U);
    ASSERT_NE(a, nullptr);
    const vne::events::WindowId first = a->getId();
    manager_->removeWindow(a);
    const auto b = manager_->openWindow("b", 16U, 16U);
    ASSERT_NE(b, nullptr);

    EXPECT_NE(first, vne::events::kInvalidWindowId);
    EXPECT_NE(b->getId(), vne::events::kInvalidWindowId);
    EXPECT_NE(b->getId(), first);
}

TEST_F(WindowManagerTest, FindWindowResolvesOnlyItsOwnWindows) {
    const auto window = manager_->openWindow("findme", 16U, 16U);
    ASSERT_NE(window, nullptr);
    const vne::events::WindowId id = window->getId();

    EXPECT_EQ(manager_->findWindow(id), window);
    EXPECT_EQ(manager_->findWindow(vne::events::kInvalidWindowId), nullptr);

    manager_->removeWindow(window);
    EXPECT_EQ(manager_->findWindow(id), nullptr);
}

TEST_F(WindowManagerTest, ShouldCloseReportsAnyAndShouldCloseAllReportsEvery) {
    EXPECT_FALSE(manager_->shouldClose());
    EXPECT_FALSE(manager_->shouldCloseAll()) << "no window is not the same as all closed";
    const auto a = manager_->openWindow("a", 16U, 16U);
    const auto b = manager_->openWindow("b", 16U, 16U);
    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);
    EXPECT_FALSE(manager_->shouldClose());

    a->close();
    EXPECT_TRUE(manager_->shouldClose());
    EXPECT_FALSE(manager_->shouldCloseAll());

    b->close();
    EXPECT_TRUE(manager_->shouldCloseAll());
}

TEST_F(WindowManagerTest, DestroyAllWindowsKeepsTheManagerUsable) {
    ASSERT_NE(manager_->openWindow("a", 16U, 16U), nullptr);
    ASSERT_NE(manager_->openWindow("b", 16U, 16U), nullptr);
    EXPECT_EQ(manager_->getWindowCount(), 2U);

    manager_->destroyAllWindows();

    EXPECT_EQ(manager_->getWindowCount(), 0U);
    EXPECT_EQ(manager_->getPrimaryWindow(), nullptr);
    EXPECT_TRUE(manager_->isInitialized());
    EXPECT_NE(manager_->openWindow("c", 16U, 16U), nullptr);
}

TEST_F(WindowManagerTest, LifecycleEventsNeedNoWindow) {
    WindowManager::notifyApplicationLifecycle(ApplicationLifecycle::ePause);
    WindowManager::notifyApplicationLifecycle(ApplicationLifecycle::eResume);
    WindowManager::notifyApplicationLifecycle(ApplicationLifecycle::eLowMemory);

    const std::vector<EventType> expected = {EventType::eApplicationPause,
                                             EventType::eApplicationResume,
                                             EventType::eApplicationLowMemory};
    EXPECT_EQ(recorder_.types(), expected);
}

}  // namespace
}  // namespace vne::xwin::test
