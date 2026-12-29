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

TEST_F(X11NativeWindowTest, RemovedWindowIsGoneFromTheServer) {
    const ::Window id = window_->getNativeHandle().x11_window_id;
    ASSERT_TRUE(serverHas(id));

    manager_->removeWindow(window_);
    manager_->processEvents();

    EXPECT_FALSE(serverHas(id));
}

}  // namespace
}  // namespace vne::xwin::test
