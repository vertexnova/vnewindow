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

#include "common/event_recorder.h"
#include "common/native_backend.h"

#include <gtest/gtest.h>

#include <memory>
#include <set>
#include <string>
#include <vector>

namespace vne::xwin::test {
namespace {

constexpr WindowAPI kBackend = WindowAPI::VNE_TEST_BACKEND;

class WindowTest : public NativeBackendTest {
   protected:
    void SetUp() override { connect(kBackend); }
};

/** True when the handle has what a renderer needs to create a surface. */
bool hasNativeObject(const NativeWindowHandle& handle) {
    return handle.hwnd != nullptr || handle.ns_view != nullptr || handle.ui_view != nullptr
           || handle.x11_window_id != 0U || handle.wl_surface != nullptr || handle.a_native_window != nullptr
           || handle.canvas_id != nullptr;
}

/** Every command of the public API. For a window that may already be gone. */
void useEveryCommand(Window& window) {
    const std::vector<uint8_t> icon(16U * 16U * 4U, 0xFFU);
    WindowLimits limits;
    limits.min_size = {32U, 32U};
    limits.has_min_size = true;

    window.setTitle("late");
    window.setWindowLimits(limits);
    window.resize(80U, 60U);
    window.setPosition(20, 30);
    window.setResizable(false);
    window.setAlwaysOnTop(true);
    window.setCursor(WindowCursor::eHidden);
    window.setWindowIcon(icon, 16U, 16U);
    window.setWindowMode(WindowMode::eBorderless);
    window.setFullscreen(true);
    window.maximize();
    window.minimize();
    window.restore();
    window.hide();
    window.show();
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

TEST_F(WindowTest, WindowOutlivingItsManagerIsClosedAndSafeToCall) {
    const auto window = manager_->openWindow(hiddenWindow("survivor"));
    ASSERT_NE(window, nullptr) << WindowFactory::getLastError();
    const auto id = window->getId();

    manager_.reset();

    EXPECT_FALSE(window->isOpen());
    EXPECT_FALSE(hasNativeObject(window->getNativeHandle()));
    EXPECT_EQ(window->getId(), id);
    EXPECT_EQ(window->getTitle(), "survivor");
    useEveryCommand(*window);
    window->close();
    EXPECT_FALSE(window->isOpen());
}

TEST_F(WindowTest, EveryCommandIsSafeAfterTheWindowIsClosed) {
    const auto window = manager_->openWindow(hiddenWindow());
    ASSERT_NE(window, nullptr) << WindowFactory::getLastError();
    manager_->processEvents();

    window->close();
    manager_->processEvents();
    useEveryCommand(*window);
    manager_->focusWindow(window);
    manager_->removeWindow(window);
    manager_->removeWindow(window);
    manager_->processEvents();

    EXPECT_FALSE(window->isOpen());
    EXPECT_EQ(manager_->getWindowCount(), 0U);
}

TEST_F(WindowTest, EventsOfARemovedWindowAreDropped) {
    EventRecorder recorder;
    const auto window = manager_->openWindow(hiddenWindow());
    ASSERT_NE(window, nullptr) << WindowFactory::getLastError();
    manager_->processEvents();
    const auto id = window->getId();

    // Some window systems have not told us about these yet when the window goes.
    window->resize(90U, 70U);
    window->setPosition(30, 40);
    window->setTitle("removed");
    manager_->removeWindow(window);
    recorder.clear();
    manager_->processEvents();
    manager_->processEvents();

    for (const RecordedEvent& event : recorder.events()) {
        EXPECT_NE(event.window_id, id) << "an event of the removed window arrived";
    }
}

TEST_F(WindowTest, WindowsOpenedAndRemovedInMixedOrderStayIndependent) {
    if (!manager_->getCapabilities().multiple_windows) {
        GTEST_SKIP() << "one window only";
    }
    std::vector<std::shared_ptr<Window>> windows;
    for (int i = 0; i < 4; ++i) {
        windows.push_back(manager_->openWindow(hiddenWindow("window " + std::to_string(i))));
        ASSERT_NE(windows.back(), nullptr) << WindowFactory::getLastError();
    }

    manager_->removeWindow(windows[1]);
    manager_->processEvents();
    const auto last = manager_->openWindow(hiddenWindow("last"));
    ASSERT_NE(last, nullptr) << WindowFactory::getLastError();
    manager_->removeWindow(windows[3]);
    manager_->removeWindow(windows[0]);
    manager_->processEvents();

    EXPECT_EQ(manager_->getWindowCount(), 2U);
    EXPECT_TRUE(windows[2]->isOpen());
    EXPECT_TRUE(last->isOpen());
    EXPECT_NE(windows[2]->getId(), last->getId());
    for (const std::size_t index : {0U, 1U, 3U}) {
        EXPECT_FALSE(windows[index]->isOpen()) << "window " << index;
    }

    manager_->destroyAllWindows();

    EXPECT_EQ(manager_->getWindowCount(), 0U);
    EXPECT_FALSE(windows[2]->isOpen());
    EXPECT_FALSE(last->isOpen());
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
