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

/* Window ownership, and what may happen while the window system is calling into the application. */

#include "common/window_registry.h"

#include "vertexnova/xwin/window_factory.h"

#include "common/event_recorder.h"
#include "common/fake_platform.h"

#include <gtest/gtest.h>

#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace vne::xwin::test {
namespace {

class WindowRegistryTest : public ::testing::Test {
   protected:
    void SetUp() override {
        std::string error;
        ASSERT_TRUE(registry_->connect(error));
        state_->calls.clear();
    }
    std::shared_ptr<Window> open(const char* title = "test") {
        return registry_->openWindow(WindowDescriptor(title, 100U, 50U));
    }

    EventRecorder recorder_;
    std::shared_ptr<FakeState> state_ = std::make_shared<FakeState>();
    std::unique_ptr<WindowRegistry> registry_ =
        std::make_unique<WindowRegistry>(std::make_unique<FakePlatform>(state_));
};

// ---------------------------------------------------------------------------
// Failures
// ---------------------------------------------------------------------------

TEST_F(WindowRegistryTest, FailedConnectReportsTheReasonAndNeverDisconnects) {
    const auto state = std::make_shared<FakeState>();
    state->can_connect = false;
    {
        WindowRegistry registry(std::make_unique<FakePlatform>(state));
        std::string error;
        EXPECT_FALSE(registry.connect(error));
        EXPECT_EQ(error, "fake error");
        EXPECT_FALSE(registry.isConnected());
        EXPECT_EQ(registry.openWindow(WindowDescriptor{}), nullptr);
    }
    EXPECT_EQ(state->count("disconnect"), 0);
}

TEST_F(WindowRegistryTest, FailedCreateSetsTheErrorAndLeavesNoWindow) {
    state_->can_create = false;
    EXPECT_EQ(open(), nullptr);
    EXPECT_EQ(WindowFactory::getLastError(), "fake error");
    EXPECT_TRUE(registry_->windows().empty());
    EXPECT_EQ(registry_->primaryWindow(), nullptr);
    EXPECT_EQ(state_->live_windows, 0);

    state_->can_create = true;
    EXPECT_NE(open(), nullptr);
    EXPECT_TRUE(WindowFactory::getLastError().empty());
}

TEST_F(WindowRegistryTest, SingleWindowBackendRefusesASecondWindow) {
    state_->capabilities.multiple_windows = false;
    const auto first = open();
    ASSERT_NE(first, nullptr);
    EXPECT_EQ(open(), nullptr);
    EXPECT_FALSE(WindowFactory::getLastError().empty());

    registry_->removeWindow(first);
    EXPECT_NE(open(), nullptr);
}

// ---------------------------------------------------------------------------
// Ownership
// ---------------------------------------------------------------------------

TEST_F(WindowRegistryTest, PrimaryWindowMovesOnWhenItIsRemoved) {
    const auto a = open("a");
    const auto b = open("b");
    const auto c = open("c");
    EXPECT_EQ(registry_->primaryWindow(), a);

    registry_->setPrimaryWindow(c);
    registry_->removeWindow(c);
    EXPECT_EQ(registry_->primaryWindow(), a);
    registry_->removeWindow(a);
    EXPECT_EQ(registry_->primaryWindow(), b);
    registry_->removeWindow(b);
    EXPECT_EQ(registry_->primaryWindow(), nullptr);
}

TEST_F(WindowRegistryTest, WindowsOfOtherManagersAreIgnored) {
    const auto own = open();
    WindowRegistry other(std::make_unique<FakePlatform>(std::make_shared<FakeState>()));
    std::string error;
    ASSERT_TRUE(other.connect(error));
    const auto foreign = other.openWindow(WindowDescriptor{});
    ASSERT_NE(foreign, nullptr);

    registry_->setPrimaryWindow(foreign);
    registry_->focusWindow(foreign);
    registry_->removeWindow(foreign);
    registry_->removeWindow(nullptr);

    EXPECT_EQ(registry_->primaryWindow(), own);
    EXPECT_EQ(state_->count("focusWindow"), 0);
    EXPECT_TRUE(foreign->isOpen());
}

TEST_F(WindowRegistryTest, FocusFollowsReportsAndIsClearedByRemoval) {
    const auto a = open("a");
    const auto b = open("b");
    EXPECT_EQ(registry_->focusedWindow(), nullptr);

    // Some window systems report the gain before the loss.
    WindowController::from(*a).notifyFocus(true);
    WindowController::from(*b).notifyFocus(true);
    WindowController::from(*a).notifyFocus(false);
    EXPECT_EQ(registry_->focusedWindow(), b);

    registry_->removeWindow(b);
    EXPECT_EQ(registry_->focusedWindow(), nullptr);
}

TEST_F(WindowRegistryTest, ClosedWindowCannotBeFocused) {
    const auto window = open();
    registry_->focusWindow(window);
    EXPECT_EQ(state_->count("focusWindow"), 1);

    WindowController::from(*window).requestClose();
    registry_->focusWindow(window);
    EXPECT_EQ(state_->count("focusWindow"), 1);
}

TEST_F(WindowRegistryTest, WindowOutlivingItsManagerIsClosedAndSafeToCall) {
    const auto window = open("survivor");
    const auto id = window->getId();

    registry_.reset();

    EXPECT_EQ(state_->live_windows, 0);
    EXPECT_FALSE(window->isOpen());
    EXPECT_EQ(window->getId(), id);
    EXPECT_EQ(window->getTitle(), "survivor");
    EXPECT_EQ(window->getNativeHandle().x11_window_id, 0U);
    window->resize(10U, 10U);
    window->show();
    window->setCursor(WindowCursor::eHidden);
    window->close();
    EXPECT_EQ(state_->calls.back(), "disconnect");
}

// ---------------------------------------------------------------------------
// Shutdown
// ---------------------------------------------------------------------------

TEST_F(WindowRegistryTest, ShutdownDestroysEveryWindowThenDisconnectsOnce) {
    const auto a = open("a");
    const auto b = open("b");
    state_->calls.clear();

    registry_->shutdown();
    registry_->shutdown();
    registry_.reset();

    EXPECT_EQ(state_->calls, (std::vector<std::string>{"destroy", "destroy", "disconnect"}));
}

TEST_F(WindowRegistryTest, NothingWorksAfterShutdown) {
    registry_->setClipboardText("text");
    EXPECT_EQ(registry_->clipboardText(), "text");
    EXPECT_FALSE(registry_->monitors().empty());
    registry_->shutdown();
    state_->calls.clear();

    EXPECT_EQ(open(), nullptr);
    EXPECT_FALSE(WindowFactory::getLastError().empty());
    EXPECT_TRUE(registry_->clipboardText().empty());
    EXPECT_TRUE(registry_->monitors().empty());
    registry_->pumpEvents();
    EXPECT_TRUE(state_->calls.empty());
}

// ---------------------------------------------------------------------------
// Calls from inside the window system's callbacks
// ---------------------------------------------------------------------------

TEST_F(WindowRegistryTest, WindowRemovedDuringThePumpIsFreedAfterIt) {
    auto window = open();
    state_->on_pump = [&] {
        registry_->removeWindow(window);
        window.reset();
        EXPECT_TRUE(registry_->windows().empty());
        EXPECT_EQ(state_->live_windows, 1) << "the backend may still be using it";
    };

    registry_->pumpEvents();

    EXPECT_EQ(state_->live_windows, 0);
}

TEST_F(WindowRegistryTest, WindowCanBeOpenedDuringThePump) {
    state_->on_pump = [&] { EXPECT_NE(open(), nullptr); };
    registry_->pumpEvents();
    EXPECT_EQ(registry_->windows().size(), 1U);
}

TEST_F(WindowRegistryTest, PumpDoesNotReenterItself) {
    state_->on_pump = [&] { registry_->pumpEvents(); };
    registry_->pumpEvents();
    EXPECT_EQ(state_->count("pumpEvents"), 1);
}

TEST_F(WindowRegistryTest, ShutdownDuringThePumpDisconnectsAfterIt) {
    const auto window = open();
    state_->on_pump = [&] {
        registry_->shutdown();
        EXPECT_FALSE(registry_->isConnected());
        EXPECT_FALSE(window->isOpen());
        EXPECT_EQ(open(), nullptr);
        EXPECT_EQ(state_->count("disconnect"), 0);
        EXPECT_EQ(state_->live_windows, 1);
    };

    registry_->pumpEvents();

    EXPECT_EQ(state_->live_windows, 0);
    EXPECT_EQ(state_->count("disconnect"), 1);
    EXPECT_EQ(state_->calls.back(), "disconnect");
}

TEST_F(WindowRegistryTest, LiveResizeCallbackMayRemoveItsOwnWindow) {
    std::shared_ptr<Window> window;
    int ticks = 0;
    WindowDescriptor descriptor("live", 100U, 50U);
    descriptor.on_live_resize = [&] {
        ++ticks;
        registry_->removeWindow(window);
        EXPECT_EQ(state_->live_windows, 1);
    };
    window = registry_->openWindow(descriptor);
    ASSERT_NE(window, nullptr);
    state_->on_pump = [&] {
        WindowController& controller = WindowController::from(*window);
        controller.liveResizeTick();
        controller.liveResizeTick();
    };

    registry_->pumpEvents();

    EXPECT_EQ(ticks, 1) << "a closed window gets no more ticks";
    EXPECT_EQ(state_->live_windows, 0);
}

// ---------------------------------------------------------------------------
// Render thread
// ---------------------------------------------------------------------------

TEST_F(WindowRegistryTest, RenderThreadNeverSeesHalfOfASizeChange) {
    constexpr uint32_t kIterations = 20000U;
    WindowDescriptor descriptor("threads", 1U, 1U);
    descriptor.enable_events = false;
    descriptor.enable_input = false;
    const auto window = registry_->openWindow(descriptor);
    ASSERT_NE(window, nullptr);
    std::atomic<bool> is_reader_ready{false};
    std::atomic<uint32_t> torn{0U};

    // Width and height always change together, so a reader that sees them differ saw half a change.
    std::thread reader([&] {
        is_reader_ready.store(true);
        for (uint32_t i = 0; i < kIterations; ++i) {
            const WindowSize size = window->getSize();
            const WindowSize framebuffer = window->getFramebufferSize();
            if (size.width != size.height || framebuffer.width != framebuffer.height) {
                torn.fetch_add(1U);
            }
            (void)window->getNativeHandle();
        }
    });
    // atomic::wait needs macOS 11; the project builds for 10.15.
    while (!is_reader_ready.load()) {
        std::this_thread::yield();
    }
    for (uint32_t side = 1U; side <= kIterations; ++side) {
        WindowController::from(*window).notifyResize({side, side}, {side * 2U, side * 2U});
    }
    window->close();
    reader.join();

    EXPECT_EQ(torn.load(), 0U);
}

}  // namespace
}  // namespace vne::xwin::test
