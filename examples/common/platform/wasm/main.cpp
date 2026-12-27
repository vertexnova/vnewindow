/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   May 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

/**
 * @file main.cpp
 *
 * WebAssembly entry point. A blocking loop would starve the browser's event loop, so
 * emscripten_set_main_loop() calls tickFrame() once per requestAnimationFrame instead. When
 * ExampleRunner::tick() returns false the runner shuts down and the loop is cancelled.
 */

#include "common/example.h"
#include "common/example_runner.h"

#include <emscripten/emscripten.h>

#include <memory>

namespace {

std::unique_ptr<vne::xwin::examples::ExampleRunner> s_runner;

void tickFrame() {
    if (!s_runner) {
        return;
    }
    if (!s_runner->tick()) {
        s_runner->shutdown();
        s_runner.reset();
        emscripten_cancel_main_loop();
    }
}

}  // namespace

int main() {
    s_runner = std::make_unique<vne::xwin::examples::ExampleRunner>(createExample());
    if (!s_runner->initialize()) {
        s_runner.reset();
        return 1;
    }
    // A rate of 0 follows requestAnimationFrame; simulate_infinite_loop = 1 keeps main() from
    // returning, so the browser owns the lifetime from here on.
    constexpr int kFollowAnimationFrame = 0;
    constexpr int kSimulateInfiniteLoop = 1;
    emscripten_set_main_loop(tickFrame, kFollowAnimationFrame, kSimulateInfiniteLoop);
    return 0;
}
