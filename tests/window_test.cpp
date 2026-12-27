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

/* What every backend must do the same way, compiled once per backend.
 *
 * VNE_TEST_BACKEND is the WindowAPI enumerator to test; tests/CMakeLists.txt sets it.
 *
 * Maximize, fullscreen and focus are left out: they need a window manager or an input device, and
 * the virtual displays in CI have neither.
 */

#include "common/native_backend.h"

#include <gtest/gtest.h>

#include <string>

namespace vne::xwin::test {
namespace {

constexpr WindowAPI kBackend = WindowAPI::VNE_TEST_BACKEND;

class WindowTest : public NativeBackendTest {
   protected:
    void SetUp() override { connect(kBackend); }
};

/** True when the handle has what a renderer needs to create a surface. */
bool hasNativeObject(const NativeWindowHandle& handle) {
    return handle.hwnd != nullptr || handle.ns_view != nullptr || handle.x11_window_id != 0U
           || handle.wl_surface != nullptr || handle.canvas_id != nullptr;
}

TEST_F(WindowTest, OpensWithAUsableHandleAndCloses) {
    const auto window = manager_->openWindow(hiddenWindow());
    ASSERT_NE(window, nullptr) << WindowFactory::getLastError();
    EXPECT_TRUE(window->isOpen());
    EXPECT_EQ(window->getWindowAPI(), kBackend);
    EXPECT_EQ(window->getNativeHandle().api, kBackend);
    EXPECT_EQ(hasNativeObject(window->getNativeHandle()), kBackend != WindowAPI::eNullWindow);
    EXPECT_GT(window->getFramebufferWidth(), 0U);
    EXPECT_GT(window->getFramebufferHeight(), 0U);
    EXPECT_GT(window->getDpiScale(), 0.0F);
    manager_->processEvents();

    window->close();

    EXPECT_FALSE(window->isOpen());
    EXPECT_FALSE(hasNativeObject(window->getNativeHandle()));
    manager_->processEvents();
}

TEST_F(WindowTest, SettersAreSafeOnAnOpenWindow) {
    const auto window = manager_->openWindow(hiddenWindow());
    ASSERT_NE(window, nullptr) << WindowFactory::getLastError();
    const std::string title = "caf\xC3\xA9 \xE2\x82\xAC";
    const std::vector<uint8_t> icon(16U * 16U * 4U, 0xFFU);
    WindowLimits limits;
    limits.min_size = {32U, 32U};
    limits.has_min_size = true;

    window->setTitle(title);
    window->setWindowLimits(limits);
    window->resize(80U, 60U);
    window->setPosition(20, 30);
    window->setResizable(false);
    window->setAlwaysOnTop(true);
    window->setCursor(WindowCursor::eHidden);
    window->setCursor(WindowCursor::eNormal);
    window->setWindowIcon(icon, 16U, 16U);
    manager_->processEvents();

    EXPECT_TRUE(window->isOpen());
    EXPECT_EQ(window->getTitle(), title);
}

TEST_F(WindowTest, WindowsAreIndependent) {
    if (!manager_->getCapabilities().multiple_windows) {
        GTEST_SKIP() << "one window only";
    }
    const auto a = manager_->openWindow(hiddenWindow("a"));
    const auto b = manager_->openWindow(hiddenWindow("b"));
    ASSERT_NE(a, nullptr) << WindowFactory::getLastError();
    ASSERT_NE(b, nullptr) << WindowFactory::getLastError();
    EXPECT_NE(a->getId(), b->getId());

    manager_->removeWindow(a);
    manager_->processEvents();

    EXPECT_FALSE(a->isOpen());
    EXPECT_TRUE(b->isOpen());
    EXPECT_EQ(manager_->getWindowCount(), 1U);
}

TEST_F(WindowTest, ShutdownClosesWindowsAndTheBackendCanConnectAgain) {
    const auto window = manager_->openWindow(hiddenWindow());
    ASSERT_NE(window, nullptr) << WindowFactory::getLastError();

    manager_->shutdown();
    manager_->shutdown();
    EXPECT_FALSE(window->isOpen());
    EXPECT_FALSE(manager_->isInitialized());

    connect(kBackend);
    if (IsSkipped() || HasFatalFailure()) {
        return;
    }
    EXPECT_NE(manager_->openWindow(hiddenWindow()), nullptr) << WindowFactory::getLastError();
}

TEST_F(WindowTest, MonitorsMatchTheCapability) {
    const auto monitors = manager_->getMonitors();
    EXPECT_EQ(!monitors.empty(), manager_->getCapabilities().monitors);
    for (std::size_t i = 0; i < monitors.size(); ++i) {
        EXPECT_EQ(monitors[i].index, i);
        EXPECT_GT(monitors[i].bounds.size.width, 0U);
        EXPECT_GT(monitors[i].bounds.size.height, 0U);
        EXPECT_GT(monitors[i].dpi_scale, 0.0F);
    }
}

}  // namespace
}  // namespace vne::xwin::test
