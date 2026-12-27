/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   August 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

/**
 * @file example.cpp
 *
 * 04_multi_window - Several windows and where their events go.
 *
 * Opens a main window and child windows. Every event is logged with the id and title of the
 * window that produced it.
 *
 * Controls:
 *   N   - open a child window
 *   F   - focus the next window
 *   P   - set the focused window as primary
 *   C   - close the focused window; on the main window this quits
 *   ESC - quit (handled by ExampleRunner)
 */

#include "common/clear_pass.h"
#include "common/describe.h"
#include "common/example.h"
#include "common/example_log.h"

#include "vertexnova/events/events.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_descriptor.h"
#include "vertexnova/xwin/window_manager.h"

#include <algorithm>
#include <cstdint>
#include <iomanip>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

namespace {

namespace events = vne::events;
using vne::xwin::examples::ClearPass;

constexpr std::string_view kMainTitle{"04 Multi-Window"};

/** Size of each child window. */
constexpr vne::xwin::WindowSize kChildSize{400U, 300U};

/** Offset of the first child from the main window, and between children, in window units. */
constexpr int kCascadeStep{40};

/**
 * Where children cascade from when the main window reports (0, 0). On the web the page shell
 * leaves fill mode and places the main panel at this point.
 */
constexpr int kFallbackOrigin{24};

class MultiWindowExample final : public vne::xwin::examples::IExample {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        return {.title = std::string{kMainTitle}, .width = 640U, .height = 480U};
    }

    bool onInit(vne::xwin::Window& main, vne::xwin::WindowManager& manager) override {
        manager_ = &manager;
        main_ = manager.getPrimaryWindow();
        titles_[main.getId()] = std::string{kMainTitle};

        VNE_LOG_INFO << "=== " << kMainTitle << " ===";
        logWindowList("startup");
        logHelp();

        if (!manager.getCapabilities().multiple_windows) {
            VNE_LOG_INFO << "This backend hosts a single window; child windows are skipped.";
            return true;
        }
        if (manager.getWindowAPI() == vne::xwin::WindowAPI::eWasmWindow) {
            VNE_LOG_INFO << "Web: each window is a panel inside #vne-desktop; click a panel to focus it, then type.";
        }
        openChild();
        openChild();
        if (main_) {
            manager.focusWindow(main_);
        }
        return true;
    }

    void onEvent(const events::Event& event) override {
        using events::EventType;
        const std::string tag = windowTag(event.windowId());

        switch (event.type()) {
            case EventType::eKeyPressed: {
                const auto& key = static_cast<const events::KeyPressedEvent&>(event);
                VNE_LOG_INFO << tag << " [KEY] DOWN " << vne::xwin::examples::describe(key.keyCode());
                handleCommand(key.keyCode());
                return;
            }
            case EventType::eKeyReleased: {
                const auto& key = static_cast<const events::KeyReleasedEvent&>(event);
                VNE_LOG_INFO << tag << " [KEY] UP " << vne::xwin::examples::describe(key.keyCode());
                return;
            }
            case EventType::eMouseButtonPressed: {
                const auto& button = static_cast<const events::MouseButtonPressedEvent&>(event);
                VNE_LOG_INFO << tag << " [MOUSE] BTN DOWN at (" << std::fixed << std::setprecision(0) << button.x()
                             << ", " << button.y() << ")";
                return;
            }
            case EventType::eMouseMoved: {
                if (!events::Input::isMouseButtonPressed(static_cast<int>(events::MouseButton::eLeft))) {
                    return;
                }
                const auto& moved = static_cast<const events::MouseMovedEvent&>(event);
                VNE_LOG_INFO << tag << " [MOUSE] DRAG at (" << std::fixed << std::setprecision(0) << moved.x() << ", "
                             << moved.y() << ")";
                return;
            }
            case EventType::eWindowFocus: {
                const auto& focus = static_cast<const events::WindowFocusEvent&>(event);
                VNE_LOG_INFO << tag << " [WINDOW] FOCUS " << (focus.focused() ? "gained" : "lost");
                return;
            }
            case EventType::eWindowClose:
                VNE_LOG_INFO << tag << " [WINDOW] CLOSE";
                // A closed window stays hidden until the application removes it. The runner owns
                // the main window and ends the example when it closes.
                if (!isMain(event.windowId())) {
                    closeChild(event.windowId());
                }
                return;
            case EventType::eWindowResize: {
                const auto& resize = static_cast<const events::WindowResizeEvent&>(event);
                VNE_LOG_INFO << tag << " [WINDOW] RESIZE " << resize.width() << "x" << resize.height();
                return;
            }
            default:
                return;
        }
    }

    bool onFrame(float /*dt_seconds*/) override {
        if (should_quit_) {
            return false;
        }
        for (const auto& [id, pass] : clear_passes_) {
            pass->render();
        }
        return true;
    }

    void onShutdown() override {
        logWindowList("shutdown");
        clear_passes_.clear();
        main_.reset();
        manager_ = nullptr;
    }

   private:
    [[nodiscard]] bool isMain(events::WindowId id) const { return main_ && main_->getId() == id; }

    [[nodiscard]] std::string windowTag(events::WindowId id) const {
        const auto found = titles_.find(id);
        const std::string_view title = found != titles_.end() ? std::string_view{found->second} : "(closed)";
        return "[win=" + std::to_string(static_cast<std::uint32_t>(id)) + " title=\"" + std::string{title} + "\"]";
    }

    void handleCommand(events::KeyCode key) {
        switch (key) {
            case events::KeyCode::eN:
                openChild();
                break;
            case events::KeyCode::eF:
                cycleFocus();
                break;
            case events::KeyCode::eP:
                setPrimaryFocused();
                break;
            case events::KeyCode::eC:
                closeFocused();
                break;
            default:
                break;
        }
    }

    static void logHelp() {
        VNE_LOG_INFO << "Controls: N=new  F=focus next  P=set primary  C=close focused  ESC=quit";
        VNE_LOG_INFO << "Two child windows open at startup, cascaded. Press N for more.";
        VNE_LOG_INFO << "Click and type in different windows to see where the events go.";
    }

    void logWindowList(std::string_view phase) const {
        if (manager_ == nullptr) {
            return;
        }
        const auto windows = manager_->getWindows();
        VNE_LOG_INFO << "--- " << phase << " - windows: " << windows.size() << " ---";
        const auto primary = manager_->getPrimaryWindow();
        const auto focused = manager_->getFocusedWindow();
        for (const auto& window : windows) {
            if (!window) {
                continue;
            }
            const events::WindowId id = window->getId();
            std::string flags;
            if (primary && primary->getId() == id) {
                flags += " primary";
            }
            if (focused && focused->getId() == id) {
                flags += " focused";
            }
            VNE_LOG_INFO << "  " << windowTag(id) << flags;
        }
    }

    void openChild() {
        if (manager_ == nullptr) {
            return;
        }
        const std::string title = "Child " + std::to_string(++child_count_);
        vne::xwin::WindowDescriptor descriptor(title, kChildSize.width, kChildSize.height);
        descriptor.focused = false;

        // Cascade, so every title bar stays visible.
        if (main_) {
            const vne::xwin::WindowPosition origin = main_->getPosition();
            const bool has_origin = origin.x != 0 || origin.y != 0;
            const int base_x = has_origin ? origin.x : kFallbackOrigin;
            const int base_y = has_origin ? origin.y : kFallbackOrigin;
            const int offset = static_cast<int>(child_count_) * kCascadeStep;
            descriptor.position = {base_x + offset, base_y + offset};
        }

        std::shared_ptr<vne::xwin::Window> child = manager_->openWindow(descriptor);
        if (!child) {
            VNE_LOG_WARN << "openWindow(\"" << title << "\") failed; this platform may host one window only.";
            return;
        }
        titles_[child->getId()] = title;
        clear_passes_.emplace(child->getId(), std::make_unique<ClearPass>(child));
        const vne::xwin::WindowPosition position = child->getPosition();
        VNE_LOG_INFO << "Opened " << title << " id=" << static_cast<std::uint32_t>(child->getId()) << " at ("
                     << position.x << ", " << position.y << ")";
        logWindowList("after open");
    }

    void cycleFocus() {
        if (manager_ == nullptr) {
            return;
        }
        auto windows = manager_->getWindows();
        std::erase_if(windows, [](const std::shared_ptr<vne::xwin::Window>& window) { return !window; });
        if (windows.size() <= 1U) {
            VNE_LOG_INFO << "Only one window open - nothing to focus.";
            return;
        }
        const auto focused = manager_->getFocusedWindow();
        auto next = windows.begin();
        if (focused) {
            const auto current =
                std::find_if(windows.begin(), windows.end(), [&focused](const std::shared_ptr<vne::xwin::Window>& w) {
                    return w->getId() == focused->getId();
                });
            if (current != windows.end() && std::next(current) != windows.end()) {
                next = std::next(current);
            }
        }
        // The window system answers later, with a focus event.
        manager_->focusWindow(*next);
        VNE_LOG_INFO << "Asked to focus id=" << static_cast<std::uint32_t>((*next)->getId());
    }

    void setPrimaryFocused() {
        if (manager_ == nullptr) {
            return;
        }
        const auto focused = manager_->getFocusedWindow();
        if (!focused) {
            VNE_LOG_INFO << "No focused window.";
            return;
        }
        manager_->setPrimaryWindow(focused);
        VNE_LOG_INFO << "Primary set to id=" << static_cast<std::uint32_t>(focused->getId());
        logWindowList("after set primary");
    }

    void closeFocused() {
        if (manager_ == nullptr) {
            return;
        }
        const auto focused = manager_->getFocusedWindow();
        if (!focused) {
            VNE_LOG_INFO << "No focused window to close.";
            return;
        }
        if (isMain(focused->getId())) {
            // The runner still draws into the main window, so the example ends instead of removing it.
            VNE_LOG_INFO << "Closing the main window - the example exits.";
            should_quit_ = true;
            return;
        }
        closeChild(focused->getId());
    }

    void closeChild(events::WindowId id) {
        VNE_LOG_INFO << "Closing id=" << static_cast<std::uint32_t>(id);
        // The pass holds a context on the window, so it goes first.
        clear_passes_.erase(id);
        manager_->removeWindow(manager_->findWindow(id));
        titles_.erase(id);
        logWindowList("after close");
    }

    vne::xwin::WindowManager* manager_{nullptr};
    std::shared_ptr<vne::xwin::Window> main_;
    std::unordered_map<events::WindowId, std::string> titles_;
    std::unordered_map<events::WindowId, std::unique_ptr<ClearPass>> clear_passes_;
    std::uint32_t child_count_{0U};
    bool should_quit_{false};
};

}  // namespace

std::unique_ptr<vne::xwin::examples::IExample> createExample() {
    return std::make_unique<MultiWindowExample>();
}
