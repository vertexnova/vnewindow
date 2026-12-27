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
 * @file example.cpp
 *
 * 06_clipboard - Copy and paste text between this window and other applications.
 *
 * Out: press C here, then paste in a text editor.
 * In:  copy some text in a text editor, then press V here. The window title shows it.
 *
 * In a browser the page only sees what is pasted into it, so press Ctrl+V (Cmd+V on macOS) there.
 * Copying out works with C; if the browser refuses, press Ctrl+C (Cmd+C) after it.
 */

#include "common/example.h"
#include "common/example_log.h"

#include "vertexnova/events/events.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_manager.h"

#include <cstdint>
#include <memory>
#include <string>

namespace {

namespace events = vne::events;

class ClipboardExample final : public vne::xwin::examples::IExample {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        return {.title = "06 Clipboard - C copies, V pastes", .width = 640U, .height = 400U};
    }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& manager) override {
        window_ = &window;
        manager_ = &manager;
        if (!manager.getCapabilities().clipboard) {
            VNE_LOG_WARN << "This window system has no clipboard support; C and V do nothing.";
        }
        VNE_LOG_INFO << "Copy out: press C in this window, then paste in a text editor.";
        VNE_LOG_INFO << "Paste in: copy text in a text editor, then press V in this window.";
        if (window.getWindowAPI() == vne::xwin::WindowAPI::eWasmWindow) {
            VNE_LOG_INFO << "In a browser, paste with Ctrl+V (Cmd+V on macOS): the page sees only what is pasted.";
        }
        VNE_LOG_INFO << "The window title shows the text. ESC quits.";
        return true;
    }

    void onEvent(const events::Event& event) override {
        if (event.type() != events::EventType::eKeyPressed || manager_ == nullptr
            || !manager_->getCapabilities().clipboard) {
            return;
        }
        const events::KeyCode key = static_cast<const events::KeyPressedEvent&>(event).keyCode();
        if (key == events::KeyCode::eC) {
            const std::string text = "Hello from vne::xwin, copy " + std::to_string(++copy_count_);
            manager_->setClipboardText(text);
            report("Copied: " + text);
        } else if (key == events::KeyCode::eV) {
            const std::string text = manager_->getClipboardText();
            report(text.empty() ? "The clipboard holds no text" : "Pasted: " + text);
        }
    }

    void onShutdown() override {
        window_ = nullptr;
        manager_ = nullptr;
    }

   private:
    void report(const std::string& result) {
        window_->setTitle(result);
        VNE_LOG_INFO << result;
    }

    vne::xwin::Window* window_{nullptr};
    vne::xwin::WindowManager* manager_{nullptr};
    std::uint32_t copy_count_{0U};
};

}  // namespace

std::unique_ptr<vne::xwin::examples::IExample> createExample() {
    return std::make_unique<ClipboardExample>();
}
