#pragma once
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

/** @file event_recorder.h Records what a test puts on vne::events::EventManager. */

#include <vertexnova/events/events.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace vne::xwin::test {

/** @brief One dispatched event. Only the fields its type carries are filled in. */
struct RecordedEvent {
    vne::events::EventType type{};
    vne::events::WindowId window_id = vne::events::kInvalidWindowId;
    vne::events::KeyCode key = vne::events::KeyCode::eUnknown;
    vne::events::MouseButton button = vne::events::MouseButton::eUnknown;
    uint8_t modifiers = 0;
    uint32_t touch_id = 0;
    double x = 0.0;  ///< Pointer, touch or window position
    double y = 0.0;
    double x_offset = 0.0;
    double y_offset = 0.0;
    uint32_t width = 0;
    uint32_t height = 0;
    float scale = 0.0F;
    std::array<float, 4> insets{};  ///< top, left, bottom, right
    bool focused = false;
    std::string text;
};

/**
 * @brief Subscribes to every event vne::xwin can emit for as long as it lives.
 *
 * The event queue and vne::events::Input are process-wide, so both are reset on construction and
 * destruction; no test sees what another one left behind.
 */
class EventRecorder {
   public:
    EventRecorder()
        : listener_(std::make_shared<Listener>()) {
        resetGlobalState();
        for (const vne::events::EventType type : kTypes) {
            vne::events::EventManager::instance().registerListener(type, listener_);
        }
    }
    ~EventRecorder() {
        for (const vne::events::EventType type : kTypes) {
            vne::events::EventManager::instance().unregisterListener(type, listener_.get());
        }
        resetGlobalState();
    }

    EventRecorder(const EventRecorder&) = delete;
    EventRecorder& operator=(const EventRecorder&) = delete;
    EventRecorder(EventRecorder&&) = delete;
    EventRecorder& operator=(EventRecorder&&) = delete;

    /** @brief Dispatches the queue and returns everything recorded since the last clear(). */
    const std::vector<RecordedEvent>& events() {
        vne::events::EventManager::instance().processEvents();
        return listener_->events;
    }

    std::vector<vne::events::EventType> types() {
        std::vector<vne::events::EventType> result;
        for (const RecordedEvent& event : events()) {
            result.push_back(event.type);
        }
        return result;
    }

    void clear() {
        vne::events::EventManager::instance().clearPendingEvents();
        listener_->events.clear();
    }

   private:
    using EventType = vne::events::EventType;

    static constexpr std::array kTypes = {
        EventType::eKeyPressed,
        EventType::eKeyReleased,
        EventType::eKeyRepeat,
        EventType::eTextInput,
        EventType::eMouseButtonPressed,
        EventType::eMouseButtonReleased,
        EventType::eMouseMoved,
        EventType::eMouseScrolled,
        EventType::eTouchPress,
        EventType::eTouchRelease,
        EventType::eTouchMove,
        EventType::eWindowResize,
        EventType::eWindowClose,
        EventType::eWindowFocus,
        EventType::eWindowMinimize,
        EventType::eWindowRestore,
        EventType::eWindowMove,
        EventType::eWindowDpiChanged,
        EventType::eWindowSafeAreaChanged,
        EventType::eApplicationPause,
        EventType::eApplicationResume,
        EventType::eApplicationLowMemory,
    };

    class Listener final : public vne::events::EventListener {
       public:
        void onEvent(const vne::events::Event& event) override { events.push_back(record(event)); }

        std::vector<RecordedEvent> events;
    };

    static RecordedEvent record(const vne::events::Event& event) {
        RecordedEvent out;
        out.type = event.type();
        out.window_id = event.windowId();
        switch (event.type()) {
            case EventType::eKeyPressed:
            case EventType::eKeyReleased:
            case EventType::eKeyRepeat: {
                const auto& key = static_cast<const vne::events::KeyEvent&>(event);
                out.key = key.keyCode();
                out.modifiers = key.modifiers();
                break;
            }
            case EventType::eTextInput:
                out.text = static_cast<const vne::events::TextInputEvent&>(event).text();
                break;
            case EventType::eMouseButtonPressed:
            case EventType::eMouseButtonReleased: {
                const auto& button = static_cast<const vne::events::MouseButtonEvent&>(event);
                out.button = button.button();
                out.modifiers = button.modifiers();
                out.x = button.x();
                out.y = button.y();
                break;
            }
            case EventType::eMouseMoved: {
                const auto& move = static_cast<const vne::events::MouseMovedEvent&>(event);
                out.modifiers = move.modifiers();
                out.x = move.x();
                out.y = move.y();
                break;
            }
            case EventType::eMouseScrolled: {
                const auto& scroll = static_cast<const vne::events::MouseScrolledEvent&>(event);
                out.modifiers = scroll.modifiers();
                out.x = scroll.x();
                out.y = scroll.y();
                out.x_offset = scroll.xOffset();
                out.y_offset = scroll.yOffset();
                break;
            }
            case EventType::eTouchPress:
            case EventType::eTouchRelease:
            case EventType::eTouchMove: {
                const auto& touch = static_cast<const vne::events::TouchEvent&>(event);
                out.touch_id = touch.touchId();
                out.modifiers = touch.modifiers();
                out.x = touch.x();
                out.y = touch.y();
                break;
            }
            case EventType::eWindowResize: {
                const auto& resize = static_cast<const vne::events::WindowResizeEvent&>(event);
                out.width = resize.width();
                out.height = resize.height();
                break;
            }
            case EventType::eWindowFocus:
                out.focused = static_cast<const vne::events::WindowFocusEvent&>(event).focused();
                break;
            case EventType::eWindowMove: {
                const auto& move = static_cast<const vne::events::WindowMoveEvent&>(event);
                out.x = move.x();
                out.y = move.y();
                break;
            }
            case EventType::eWindowDpiChanged:
                out.scale = static_cast<const vne::events::WindowDpiChangedEvent&>(event).scale();
                break;
            case EventType::eWindowSafeAreaChanged: {
                const auto& area = static_cast<const vne::events::WindowSafeAreaChangedEvent&>(event);
                out.insets = {area.top(), area.left(), area.bottom(), area.right()};
                break;
            }
            default:
                break;
        }
        return out;
    }

    static void resetGlobalState() {
        vne::events::EventManager::instance().clearPendingEvents();
        for (int key = 0; key < vne::events::kNumKeyStates; ++key) {
            vne::events::Input::updateKeyState(key, false);
        }
        for (int button = 0; button <= static_cast<int>(vne::events::MouseButton::eLast); ++button) {
            vne::events::Input::updateMouseButtonState(button, false);
        }
        vne::events::Input::updateMousePosition(0, 0);
        vne::events::Input::updateWindowSize(0, 0);
        vne::events::Input::nextFrame();
    }

    std::shared_ptr<Listener> listener_;
};

}  // namespace vne::xwin::test
