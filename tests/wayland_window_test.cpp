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

/* A protocol error ends the whole Wayland connection, so these tests ask the compositor whether it
 * accepted what the backend sent. Nothing is drawn and no input device is needed. */

#include "common/event_recorder.h"
#include "common/native_backend.h"

#include <gtest/gtest.h>

#include <wayland-client.h>

namespace vne::xwin::test {
namespace {

class WaylandNativeWindowTest : public NativeBackendTest {
   protected:
    void SetUp() override {
        connect(WindowAPI::eWaylandWindow);
        if (IsSkipped() || HasFatalFailure()) {
            return;
        }
        window_ = manager_->openWindow(WindowDescriptor("vnexwin-test", 64U, 48U));
        ASSERT_NE(window_, nullptr) << WindowFactory::getLastError();
        display_ = static_cast<wl_display*>(window_->getNativeHandle().wl_display);
        ASSERT_NE(display_, nullptr);
    }

    /** Sends everything, waits until the compositor has handled it, and dispatches the answers. */
    void expectAccepted() {
        ASSERT_GE(wl_display_roundtrip(display_), 0) << "the compositor ended the connection";
        manager_->processEvents();
        EXPECT_EQ(wl_display_get_error(display_), 0);
    }

    std::shared_ptr<Window> window_;
    wl_display* display_ = nullptr;
};

TEST_F(WaylandNativeWindowTest, WindowIsConfiguredWhenOpenWindowReturns) {
    // A renderer may attach a buffer from here on; before the first configure that is an error.
    EXPECT_TRUE(window_->isVisible());
    EXPECT_NE(window_->getNativeHandle().wl_surface, nullptr);
    expectAccepted();
}

TEST_F(WaylandNativeWindowTest, FramebufferIsTheSizeTimesTheScale) {
    EventRecorder recorder;
    window_->resize(320U, 200U);

    EXPECT_EQ(window_->getSize(), (WindowSize{320U, 200U}));
    const auto scale = static_cast<uint32_t>(window_->getDpiScale());
    EXPECT_EQ(window_->getFramebufferSize(), (WindowSize{320U * scale, 200U * scale}));
    ASSERT_FALSE(recorder.events().empty());
    EXPECT_EQ(recorder.events()[0].type, vne::events::EventType::eWindowResize);
}

TEST_F(WaylandNativeWindowTest, DisablingAndFreeingThePointerIsAccepted) {
    // Two locks on one surface, or a lock left on a destroyed one, would be protocol errors.
    window_->setCursor(WindowCursor::eDisabled);
    expectAccepted();
    window_->setCursor(WindowCursor::eHidden);
    window_->setCursor(WindowCursor::eDisabled);
    expectAccepted();
    window_->close();
    ASSERT_GE(wl_display_roundtrip(display_), 0) << "the compositor ended the connection";
}

TEST_F(WaylandNativeWindowTest, MaximumBelowTheMinimumIsNotAProtocolError) {
    WindowLimits limits;
    limits.min_size = {200U, 200U};
    limits.max_size = {100U, 100U};
    limits.has_min_size = true;
    limits.has_max_size = true;

    window_->setWindowLimits(limits);
    // The limits only take effect, and are only checked, with a commit.
    wl_surface_commit(static_cast<wl_surface*>(window_->getNativeHandle().wl_surface));

    expectAccepted();
}

TEST_F(WaylandNativeWindowTest, ModeChangesAreAccepted) {
    for (const WindowMode mode :
         {WindowMode::eMaximized, WindowMode::eFullscreen, WindowMode::eBorderless, WindowMode::eWindowed}) {
        window_->setWindowMode(mode);
        EXPECT_EQ(window_->getWindowMode(), mode);
        expectAccepted();
    }
}

TEST_F(WaylandNativeWindowTest, ClosingOneWindowKeepsTheConnection) {
    const auto second = manager_->openWindow("second", 64U, 48U);
    ASSERT_NE(second, nullptr) << WindowFactory::getLastError();

    manager_->removeWindow(second);

    expectAccepted();
    EXPECT_TRUE(window_->isOpen());
}

}  // namespace
}  // namespace vne::xwin::test
