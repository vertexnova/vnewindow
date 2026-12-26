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

/* Runs against a real X server with unmapped windows, so nothing appears on screen.
 * Skipped when no display is reachable. */

#include "vertexnova/xwin/window_factory.h"

#include <gtest/gtest.h>

#include <X11/Xlib.h>

namespace {

TEST(X11WindowManagerTest, EventForSecondWindowIsNotConsumedByFirst) {
    auto mgr = vne::xwin::WindowFactory::createWindowManager(vne::xwin::WindowAPI::eX11Window);
    if (!mgr) {
        GTEST_SKIP() << vne::xwin::WindowFactory::getLastError();
    }
    vne::xwin::WindowDescriptor desc("x11-routing", 64, 64);
    desc.visible = false;
    auto first = mgr->openWindow(desc);
    auto second = mgr->openWindow(desc);
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);

    const auto handle = second->getNativeHandle();
    auto* display = static_cast<Display*>(handle.x11_display);
    XEvent ev{};
    ev.xclient.type = ClientMessage;
    ev.xclient.window = handle.x11_window_id;
    ev.xclient.message_type = XInternAtom(display, "WM_PROTOCOLS", False);
    ev.xclient.format = 32;
    ev.xclient.data.l[0] = static_cast<long>(XInternAtom(display, "WM_DELETE_WINDOW", False));
    XSendEvent(display, handle.x11_window_id, False, NoEventMask, &ev);
    XSync(display, False);

    mgr->processEvents();

    EXPECT_TRUE(first->isOpen());
    EXPECT_FALSE(second->isOpen());
    mgr->shutdown();
}

}  // namespace
