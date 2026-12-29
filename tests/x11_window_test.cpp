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

/* Real X events, sent to our own hidden windows. XSendEvent with NoEventMask delivers to the client
 * that created the window, which is us, so XSync makes every event arrive before processEvents(). */

#include "common/event_recorder.h"
#include "common/native_backend.h"

#include <gtest/gtest.h>

#include <X11/Xlib.h>
#include <X11/keysym.h>

#include <vector>

namespace vne::xwin::test {
namespace {

using vne::events::EventType;

class X11NativeWindowTest : public NativeBackendTest {
   protected:
    void SetUp() override {
        connect(WindowAPI::eX11Window);
        if (IsSkipped() || HasFatalFailure()) {
            return;
        }
        window_ = manager_->openWindow(hiddenWindow());
        ASSERT_NE(window_, nullptr) << WindowFactory::getLastError();
        display_ = static_cast<Display*>(window_->getNativeHandle().x11_display);
        manager_->processEvents();
        recorder_.clear();
    }

    void send(const Window& window, XEvent event) {
        const ::Window id = window.getNativeHandle().x11_window_id;
        event.xany.display = display_;
        event.xany.window = id;
        XSendEvent(display_, id, False, NoEventMask, &event);
    }
    void process() {
        XSync(display_, False);
        manager_->processEvents();
    }
    [[nodiscard]] XEvent closeRequest() const {
        XEvent event{};
        event.xclient.type = ClientMessage;
        event.xclient.message_type = XInternAtom(display_, "WM_PROTOCOLS", False);
        event.xclient.format = 32;
        event.xclient.data.l[0] = static_cast<long>(XInternAtom(display_, "WM_DELETE_WINDOW", False));
        return event;
    }
    /** Keycode that types a plain "a", or 0. XKeysymToKeycode also finds keys that need a modifier for it. */
    [[nodiscard]] unsigned int keycodeOfPlainA() const {
        int first = 0;
        int last = 0;
        XDisplayKeycodes(display_, &first, &last);
        XKeyEvent event{};
        event.display = display_;
        for (int code = first; code <= last; ++code) {
            event.keycode = static_cast<unsigned int>(code);
            if (XLookupKeysym(&event, 0) == XK_a) {
                return event.keycode;
            }
        }
        return 0U;
    }
    static XEvent focus(int type, int mode, int detail) {
        XEvent event{};
        event.xfocus.type = type;
        event.xfocus.mode = mode;
        event.xfocus.detail = detail;
        return event;
    }
    /** True when no client holds the pointer. Asks over a connection of its own, as another program would. */
    [[nodiscard]] static bool otherClientCanGrabPointer() {
        Display* other = XOpenDisplay(nullptr);
        if (other == nullptr) {
            ADD_FAILURE() << "no second connection to the X server";
            return false;
        }
        const int result = XGrabPointer(other,
                                        XDefaultRootWindow(other),
                                        False,
                                        0,
                                        GrabModeAsync,
                                        GrabModeAsync,
                                        None,
                                        None,
                                        CurrentTime);
        XCloseDisplay(other);  // also ends the grab
        return result == GrabSuccess;
    }
    /** True when the X server still has @p id as a top-level window. */
    [[nodiscard]] bool serverHas(::Window id) const {
        ::Window root = 0;
        ::Window parent = 0;
        ::Window* children = nullptr;
        unsigned int count = 0;
        bool found = false;
        if (XQueryTree(display_, XDefaultRootWindow(display_), &root, &parent, &children, &count) != 0) {
            for (unsigned int i = 0; i < count; ++i) {
                found = found || children[i] == id;
            }
            if (children != nullptr) {
                XFree(children);
            }
        }
        return found;
    }
    static XEvent motion(int x, int y) {
        XEvent event{};
        event.xmotion.type = MotionNotify;
        event.xmotion.x = x;
        event.xmotion.y = y;
        return event;
    }
    static XEvent button(int type, unsigned int number) {
        XEvent event{};
        event.xbutton.type = type;
        event.xbutton.button = number;
        event.xbutton.x = 11;
        event.xbutton.y = 22;
        return event;
    }

    EventRecorder recorder_;
    std::shared_ptr<Window> window_;
    Display* display_ = nullptr;
};

TEST_F(X11NativeWindowTest, CloseRequestReachesOnlyItsOwnWindow) {
    const auto second = manager_->openWindow(hiddenWindow());
    ASSERT_NE(second, nullptr);

    send(*second, closeRequest());
    process();

    EXPECT_TRUE(window_->isOpen());
    EXPECT_FALSE(second->isOpen());
    EXPECT_NE(second->getNativeHandle().x11_window_id, 0U) << "kept until the application destroys it";
    ASSERT_EQ(recorder_.types(), std::vector{EventType::eWindowClose});
    EXPECT_EQ(recorder_.events()[0].window_id, second->getId());
}

TEST_F(X11NativeWindowTest, DestroyedNativeWindowClosesOurs) {
    XDestroyWindow(display_, window_->getNativeHandle().x11_window_id);
    process();

    EXPECT_FALSE(window_->isOpen());
    EXPECT_EQ(window_->getNativeHandle().x11_window_id, 0U);
    EXPECT_EQ(recorder_.types(), std::vector{EventType::eWindowClose});
}

TEST_F(X11NativeWindowTest, KeyPressBecomesKeyAndText) {
    XEvent event{};
    event.xkey.type = KeyPress;
    event.xkey.keycode = keycodeOfPlainA();
    if (event.xkey.keycode == 0U) {
        GTEST_SKIP() << "no key of the keyboard layout types a plain a";
    }
    send(*window_, event);
    event.xkey.type = KeyRelease;
    send(*window_, event);
    process();

    ASSERT_EQ(recorder_.types(), (std::vector{EventType::eKeyPressed, EventType::eTextInput, EventType::eKeyReleased}));
    EXPECT_EQ(recorder_.events()[0].key, vne::events::KeyCode::eA);
    EXPECT_EQ(recorder_.events()[1].text, "a");
}

TEST_F(X11NativeWindowTest, ButtonsCarryPositionAndWheelButtonsScroll) {
    send(*window_, button(ButtonPress, Button3));
    send(*window_, button(ButtonRelease, Button3));
    send(*window_, button(ButtonPress, Button4));
    send(*window_, button(ButtonRelease, Button4));
    process();

    ASSERT_EQ(
        recorder_.types(),
        (std::vector{EventType::eMouseButtonPressed, EventType::eMouseButtonReleased, EventType::eMouseScrolled}));
    const auto& events = recorder_.events();
    EXPECT_EQ(events[0].button, vne::events::MouseButton::eRight);
    EXPECT_DOUBLE_EQ(events[0].x, 11.0);
    EXPECT_DOUBLE_EQ(events[0].y, 22.0);
    EXPECT_DOUBLE_EQ(events[2].y_offset, 1.0) << "wheel up is positive";
}

TEST_F(X11NativeWindowTest, FocusChangesFromGrabsAreIgnored) {
    send(*window_, focus(FocusIn, NotifyGrab, NotifyNonlinear));
    send(*window_, focus(FocusIn, NotifyNormal, NotifyPointer));
    process();

    EXPECT_FALSE(window_->isFocused());
    EXPECT_TRUE(recorder_.events().empty());

    send(*window_, focus(FocusIn, NotifyNormal, NotifyNonlinear));
    process();

    EXPECT_TRUE(window_->isFocused());
    EXPECT_EQ(recorder_.types(), std::vector{EventType::eWindowFocus});
}

TEST_F(X11NativeWindowTest, FocusLossReleasesHeldKeys) {
    XEvent key{};
    key.xkey.type = KeyPress;
    key.xkey.keycode = keycodeOfPlainA();
    if (key.xkey.keycode == 0U) {
        GTEST_SKIP() << "no key of the keyboard layout types a plain a";
    }
    send(*window_, focus(FocusIn, NotifyNormal, NotifyNonlinear));
    send(*window_, key);
    send(*window_, focus(FocusOut, NotifyNormal, NotifyNonlinear));
    process();

    std::vector<EventType> without_text;
    for (const RecordedEvent& event : recorder_.events()) {
        if (event.type != EventType::eTextInput) {
            without_text.push_back(event.type);
        }
    }
    // The release goes out before the focus loss, so that it reaches the window that had the key.
    EXPECT_EQ(without_text,
              (std::vector{EventType::eWindowFocus,
                           EventType::eKeyPressed,
                           EventType::eKeyReleased,
                           EventType::eWindowFocus}));
}

TEST_F(X11NativeWindowTest, DisabledPointerCountsMovementPastTheEdges) {
    if (!isBackendRequired(WindowAPI::eX11Window)) {
        GTEST_SKIP() << "moves and holds the real pointer; set VNE_XWIN_REQUIRE_BACKENDS=x11 to run it";
    }
    window_->setCursor(WindowCursor::eDisabled);
    send(*window_, focus(FocusIn, NotifyNormal, NotifyNonlinear));
    process();
    recorder_.clear();

    // In one batch, because the pointer is moved back to the middle after each processEvents().
    send(*window_, motion(2000, 1000));
    send(*window_, motion(5000, 4000));
    send(*window_, motion(-3000, -2000));
    process();

    const auto& events = recorder_.events();
    ASSERT_EQ(recorder_.types(), std::vector(3U, EventType::eMouseMoved));
    EXPECT_DOUBLE_EQ(events[1].x - events[0].x, 3000.0);
    EXPECT_DOUBLE_EQ(events[1].y - events[0].y, 3000.0);
    EXPECT_DOUBLE_EQ(events[2].x - events[1].x, -8000.0);
    EXPECT_DOUBLE_EQ(events[2].y - events[1].y, -6000.0);

    window_->setCursor(WindowCursor::eNormal);
    recorder_.clear();
    send(*window_, motion(7, 8));
    process();
    ASSERT_FALSE(recorder_.events().empty());
    EXPECT_DOUBLE_EQ(recorder_.events()[0].x, 7.0);
    EXPECT_DOUBLE_EQ(recorder_.events()[0].y, 8.0);
}

TEST_F(X11NativeWindowTest, DisabledPointerIsGrabbedUntilTheCursorIsNormal) {
    if (!isBackendRequired(WindowAPI::eX11Window)) {
        GTEST_SKIP() << "moves and holds the real pointer; set VNE_XWIN_REQUIRE_BACKENDS=x11 to run it";
    }
    // Only a window on the screen can hold the pointer.
    WindowDescriptor descriptor = hiddenWindow();
    descriptor.visible = true;
    const auto window = manager_->openWindow(descriptor);
    ASSERT_NE(window, nullptr) << WindowFactory::getLastError();
    process();

    window->setCursor(WindowCursor::eDisabled);
    send(*window, focus(FocusIn, NotifyNormal, NotifyNonlinear));
    process();
    EXPECT_FALSE(otherClientCanGrabPointer());

    window->setCursor(WindowCursor::eNormal);
    process();
    EXPECT_TRUE(otherClientCanGrabPointer());
}

TEST_F(X11NativeWindowTest, FreedPointerReturnsToItsPlaceOutsideTheWindow) {
    if (!isBackendRequired(WindowAPI::eX11Window)) {
        GTEST_SKIP() << "moves and holds the real pointer; set VNE_XWIN_REQUIRE_BACKENDS=x11 to run it";
    }
    WindowDescriptor descriptor = hiddenWindow();
    descriptor.visible = true;
    const auto window = manager_->openWindow(descriptor);
    ASSERT_NE(window, nullptr) << WindowFactory::getLastError();
    process();
    const ::Window root = XDefaultRootWindow(display_);
    XWarpPointer(display_, None, root, 0, 0, 0, 0, 500, 400);

    window->setCursor(WindowCursor::eDisabled);
    send(*window, focus(FocusIn, NotifyNormal, NotifyNonlinear));
    process();
    window->setCursor(WindowCursor::eNormal);

    ::Window unused = 0;
    int x = 0;
    int y = 0;
    int window_x = 0;
    int window_y = 0;
    unsigned int mask = 0;
    XQueryPointer(display_, root, &unused, &unused, &x, &y, &window_x, &window_y, &mask);
    EXPECT_EQ(x, 500);
    EXPECT_EQ(y, 400);
}

TEST_F(X11NativeWindowTest, MovementOntoTheMiddleIsCounted) {
    if (!isBackendRequired(WindowAPI::eX11Window)) {
        GTEST_SKIP() << "moves and holds the real pointer; set VNE_XWIN_REQUIRE_BACKENDS=x11 to run it";
    }
    WindowDescriptor descriptor = hiddenWindow();
    descriptor.visible = true;
    const auto window = manager_->openWindow(descriptor);
    ASSERT_NE(window, nullptr) << WindowFactory::getLastError();
    process();
    window->setCursor(WindowCursor::eDisabled);
    send(*window, focus(FocusIn, NotifyNormal, NotifyNonlinear));
    process();
    process();  // the event of the move to the middle
    recorder_.clear();

    const auto middle_x = static_cast<int>(window->getWidth() / 2U);
    const auto middle_y = static_cast<int>(window->getHeight() / 2U);
    send(*window, motion(middle_x + 8, middle_y));
    send(*window, motion(middle_x, middle_y));
    process();

    ASSERT_EQ(recorder_.types(), std::vector(2U, EventType::eMouseMoved));
    EXPECT_DOUBLE_EQ(recorder_.events()[1].x - recorder_.events()[0].x, -8.0);
}

TEST_F(X11NativeWindowTest, RemovedWindowIsGoneFromTheServer) {
    const ::Window id = window_->getNativeHandle().x11_window_id;
    ASSERT_TRUE(serverHas(id));

    manager_->removeWindow(window_);
    manager_->processEvents();

    EXPECT_FALSE(serverHas(id));
}

}  // namespace
}  // namespace vne::xwin::test
