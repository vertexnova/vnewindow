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

/**
 * 13_window_resize - Resizes the window in every way and checks the result, without a user.
 *
 * Runs one step after another on the real window system and logs PASS, FAIL or SKIP for each. SKIP
 * means that the backend lacks the feature: WindowCapabilities says so, or it needs the user, as
 * minimize on Wayland and fullscreen in a browser do. Leave mouse and keyboard alone
 * while it runs; the window closes by itself after a few seconds.
 *
 * The window system answers later and through events, so every check is repeated until it holds or
 * its time is up. Checks prefer what the window system reports (sizes, focus) over values that a
 * getter would return right after the call anyway.
 */

#include "common/example_base.h"

#include "vertexnova/xwin/window_manager.h"

#include <vertexnova/logging/logging.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace {

using vne::xwin::WindowMode;
using vne::xwin::WindowPosition;
using vne::xwin::WindowSize;

constexpr float kTimeoutSeconds = 2.0F;  ///< macOS animates into fullscreen for about a second
constexpr float kPauseSeconds = 0.4F;    ///< Lets the desktop finish an animation between steps

constexpr WindowSize kTestSize{700U, 500U};
constexpr WindowPosition kTestPosition{220, 180};

struct Step {
    const char* name;
    bool supported;
    std::function<void()> run;
    std::function<bool()> check;
    std::function<void()> finish = nullptr;  ///< Optional; runs after PASS or FAIL
};

}  // namespace

class WindowResizeExample final : public vne::xwin::examples::ExampleBase {
   public:
    vne::xwin::examples::ExampleConfig configure() override { return {"13 Window Resize", 640, 480}; }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& mgr) override {
        window_ = &window;
        mgr_ = &mgr;
        addSteps();
        return true;
    }

    bool onFrame(float dt) override {
        seconds_ += dt;
        if (!is_running_) {
            if (seconds_ >= kPauseSeconds) {
                startStep();
            }
            return !is_done_;
        }
        const Step& step = steps_[current_];
        if (step.check()) {
            finishStep("PASS", passed_);
        } else if (seconds_ >= kTimeoutSeconds) {
            finishStep("FAIL", failed_);
        }
        return true;
    }

    void onShutdown() override {
        steps_.clear();
        second_.reset();
        window_ = nullptr;
        mgr_ = nullptr;
    }

   private:
    void startStep() {
        seconds_ = 0.0F;
        if (current_ == steps_.size()) {
            VNE_LOG_INFO << passed_ << " passed, " << failed_ << " failed, " << skipped_ << " skipped";
            is_done_ = true;
            return;
        }
        const Step& step = steps_[current_];
        window_->setTitle(std::string("13 Window Resize - ") + step.name);
        if (!step.supported) {
            finishStep("SKIP", skipped_);
            return;
        }
        is_running_ = true;
        step.run();
    }

    void finishStep(const char* result, int& count) {
        if (is_running_ && steps_[current_].finish) {
            steps_[current_].finish();
        }
        const WindowSize size = window_->getSize();
        const WindowPosition position = window_->getPosition();
        VNE_LOG_INFO << result << "  " << steps_[current_].name << "   (" << size.width << "x" << size.height << " at "
                     << position.x << ", " << position.y << ")";
        ++count;
        ++current_;
        is_running_ = false;
        seconds_ = 0.0F;
    }

    void addSteps() {
        const vne::xwin::WindowCapabilities caps = mgr_->getCapabilities();

        steps_.push_back({"resize",
                          caps.resize,
                          [this] { window_->resize(kTestSize.width, kTestSize.height); },
                          [this] { return window_->getSize() == kTestSize; }});
        steps_.push_back({"move",
                          caps.position,
                          [this] { window_->setPosition(kTestPosition.x, kTestPosition.y); },
                          [this] { return window_->getPosition() == kTestPosition; }});
        steps_.push_back({"maximize",
                          caps.maximize,
                          [this] {
                              before_ = window_->getSize();
                              window_->maximize();
                          },
                          [this] {
                              const WindowSize size = window_->getSize();
                              return window_->getWindowMode() == WindowMode::eMaximized && size.width > before_.width
                                     && size.height > before_.height;
                          }});
        steps_.push_back({"restore from maximized",
                          caps.maximize,
                          [this] { window_->restore(); },
                          [this] { return isWindowedAgain(); }});
        // A browser grants fullscreen only during a click or key press, so it cannot happen here.
        const bool can_fullscreen = caps.fullscreen && window_->getWindowAPI() != vne::xwin::WindowAPI::eWasmWindow;
        steps_.push_back({"fullscreen",
                          can_fullscreen,
                          [this] {
                              before_ = window_->getSize();
                              window_->setFullscreen(true);
                          },
                          [this] { return window_->isFullscreen() && coversMonitor(); }});
        steps_.push_back({"windowed from fullscreen",
                          can_fullscreen,
                          [this] { window_->setFullscreen(false); },
                          [this] { return isWindowedAgain(); }});
        // On Wayland only the user brings a minimized window back, so the steps after it would fail.
        const bool can_unminimize = caps.minimize && window_->getWindowAPI() != vne::xwin::WindowAPI::eWaylandWindow;
        steps_.push_back(
            {"minimize", can_unminimize, [this] { window_->minimize(); }, [this] { return window_->isMinimized(); }});
        steps_.push_back({"restore from minimized",
                          can_unminimize,
                          [this] { window_->restore(); },
                          [this] { return !window_->isMinimized(); }});
        steps_.push_back({"hide",
                          caps.hide,
                          [this] { window_->hide(); },
                          [this] { return !window_->isVisible() && !window_->isFocused(); }});
        steps_.push_back({"show",
                          caps.hide,
                          [this] {
                              before_ = window_->getSize();
                              window_->show();
                          },
                          [this] { return window_->isVisible() && window_->getSize() == before_; }});
        steps_.push_back({"open a second window",
                          caps.multiple_windows,
                          [this] { second_ = mgr_->openWindow("13 Window Resize - second window", 320U, 240U); },
                          [this] {
                              return second_ && second_->isOpen() && mgr_->getWindowCount() == 2U
                                     && mgr_->findWindow(second_->getId()) == second_;
                          }});
        steps_.push_back({"remove the second window",
                          caps.multiple_windows,
                          [this] { mgr_->removeWindow(second_); },
                          [this] { return second_ && !second_->isOpen() && mgr_->getWindowCount() == 1U; }});
        addClipboardStep(caps.clipboard);
    }

    /** Only when the clipboard holds text: that can be put back, a copied image could not. */
    void addClipboardStep(bool has_clipboard) {
        const std::string users_text = has_clipboard ? mgr_->getClipboardText() : std::string();
        if (has_clipboard && users_text.empty()) {
            VNE_LOG_INFO << "The clipboard step needs some text on the clipboard; copy a word first to include it.";
        }
        static constexpr const char* kSample = "vne::xwin window check";
        steps_.push_back({"clipboard",
                          !users_text.empty(),
                          [this] { mgr_->setClipboardText(kSample); },
                          [this] { return mgr_->getClipboardText() == kSample; },
                          [this, users_text] { mgr_->setClipboardText(users_text); }});
    }

    [[nodiscard]] bool isWindowedAgain() const {
        return window_->getWindowMode() == WindowMode::eWindowed && window_->getSize() == before_;
    }

    [[nodiscard]] bool coversMonitor() const {
        const auto monitors = mgr_->getMonitors();
        return std::any_of(monitors.begin(), monitors.end(), [this](const vne::xwin::MonitorInfo& monitor) {
            const WindowSize size = window_->getSize();
            // macOS keeps fullscreen windows below the camera notch, so there the height may be smaller.
            const bool may_be_shorter = window_->getWindowAPI() == vne::xwin::WindowAPI::eCocoaWindow;
            return size.width == monitor.bounds.size.width
                   && (size.height == monitor.bounds.size.height || may_be_shorter);
        });
    }

    vne::xwin::Window* window_ = nullptr;
    vne::xwin::WindowManager* mgr_ = nullptr;
    std::shared_ptr<vne::xwin::Window> second_;
    std::vector<Step> steps_;
    std::size_t current_ = 0U;
    WindowSize before_;
    float seconds_ = 0.0F;
    int passed_ = 0;
    int failed_ = 0;
    int skipped_ = 0;
    bool is_running_ = false;
    bool is_done_ = false;
};

std::unique_ptr<vne::xwin::examples::ExampleBase> createExample() {
    return std::make_unique<WindowResizeExample>();
}
