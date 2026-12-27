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

/** @file fake_platform.h A window system driven by the test. Only for vnexwin_internal_tests. */

#include "common/native_platform.h"
#include "common/native_window.h"
#include "common/window_controller.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace vne::xwin::test {

inline WindowCapabilities allCapabilities() {
    WindowCapabilities all;
    all.multiple_windows = true;
    all.monitors = true;
    all.position = true;
    all.resize = true;
    all.resizable = true;
    all.decorations = true;
    all.hide = true;
    all.minimize = true;
    all.maximize = true;
    all.fullscreen = true;
    all.always_on_top = true;
    all.transparency = true;
    all.cursor = true;
    all.icon = true;
    all.clipboard = true;
    all.text_input = true;
    return all;
}

/** @brief Behaviour and call log. Owned by the test, so it outlives the platform it describes. */
struct FakeState {
    WindowCapabilities capabilities = allCapabilities();
    bool can_connect = true;
    bool can_create = true;
    std::string error = "fake error";
    std::function<void()> on_pump;  ///< Runs inside pumpEvents(), like an OS callback

    std::vector<std::string> calls;  ///< Every call that reached the platform, in order
    int live_windows = 0;            ///< Native window objects not freed yet
    std::size_t icon_bytes = 0;

    [[nodiscard]] std::ptrdiff_t count(const std::string& call) const {
        return std::count(calls.begin(), calls.end(), call);
    }
};

inline constexpr unsigned long kFakeWindowId = 42UL;
inline constexpr float kFakeScale = 2.0F;

class FakeNativeWindow final : public INativeWindow {
   public:
    FakeNativeWindow(WindowController& controller, std::shared_ptr<FakeState> state)
        : controller_(controller)
        , state_(std::move(state)) {
        ++state_->live_windows;
    }
    ~FakeNativeWindow() override {
        FakeNativeWindow::destroy();
        --state_->live_windows;
    }

    bool create(const WindowDescriptor& descriptor, std::string& error) override {
        log("create");
        if (!state_->can_create) {
            error = state_->error;
            return false;
        }
        exists_ = true;
        const WindowSize size = descriptor.size;
        controller_.notifyScale(kFakeScale);
        controller_.notifyResize(size, {size.width * 2U, size.height * 2U});
        controller_.notifyMove(descriptor.position);
        return true;
    }
    void destroy() override {
        if (exists_) {
            exists_ = false;
            log("destroy");
        }
    }
    void show() override { log("show"); }
    void hide() override { log("hide"); }

    void setTitle(const std::string& utf8_title) override { log("setTitle " + utf8_title); }
    void setMode(WindowMode mode, uint32_t /*monitor*/) override {
        log("setMode");
        controller_.notifyMode(mode);
    }
    void setPosition(int32_t /*x*/, int32_t /*y*/) override { log("setPosition"); }
    void setSize(uint32_t /*width*/, uint32_t /*height*/) override { log("setSize"); }
    void setLimits(const WindowLimits& /*limits*/) override { log("setLimits"); }
    void setResizable(bool /*enabled*/) override { log("setResizable"); }
    void setAlwaysOnTop(bool /*enabled*/) override { log("setAlwaysOnTop"); }
    void setCursor(WindowCursor cursor) override {
        log(cursor == WindowCursor::eNormal ? "setCursor normal" : "setCursor");
    }
    void setIcon(std::span<const uint8_t> rgba, uint32_t /*width*/, uint32_t /*height*/) override {
        log("setIcon");
        state_->icon_bytes = rgba.size();
    }
    void minimize() override { log("minimize"); }
    void restore() override { log("restore"); }

    [[nodiscard]] NativeWindowHandle nativeHandle() const override {
        NativeWindowHandle handle;
        handle.api = WindowAPI::eX11Window;
        handle.x11_window_id = kFakeWindowId;
        return handle;
    }

   private:
    void log(std::string call) { state_->calls.push_back(std::move(call)); }

    WindowController& controller_;
    std::shared_ptr<FakeState> state_;
    bool exists_ = false;
};

/** @brief Reports as X11 so that handles are recognizable; no display is involved. */
class FakePlatform final : public INativePlatform {
   public:
    explicit FakePlatform(std::shared_ptr<FakeState> state)
        : state_(std::move(state)) {}

    bool connect(std::string& error) override {
        state_->calls.emplace_back("connect");
        if (!state_->can_connect) {
            error = state_->error;
        }
        return state_->can_connect;
    }
    void disconnect() override { state_->calls.emplace_back("disconnect"); }
    std::unique_ptr<INativeWindow> createWindow(WindowController& controller) override {
        return std::make_unique<FakeNativeWindow>(controller, state_);
    }
    void pumpEvents() override {
        state_->calls.emplace_back("pumpEvents");
        if (state_->on_pump) {
            state_->on_pump();
        }
    }
    void focusWindow(INativeWindow& /*window*/) override { state_->calls.emplace_back("focusWindow"); }

    void setClipboardText(const std::string& utf8_text) override { clipboard_ = utf8_text; }
    std::string clipboardText() override { return clipboard_; }

    [[nodiscard]] WindowAPI api() const noexcept override { return WindowAPI::eX11Window; }
    [[nodiscard]] std::string info() const override { return "Fake"; }
    [[nodiscard]] WindowCapabilities capabilities() const override { return state_->capabilities; }
    [[nodiscard]] std::vector<MonitorInfo> monitors() const override { return std::vector<MonitorInfo>(1); }

   private:
    std::shared_ptr<FakeState> state_;
    std::string clipboard_;
};

}  // namespace vne::xwin::test
