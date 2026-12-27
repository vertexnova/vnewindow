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

#include "common/gl/apple/main_thread.h"

#include <atomic>
#include <system_error>
#include <utility>

#import <CoreFoundation/CoreFoundation.h>
#import <Foundation/Foundation.h>

namespace vne::xwin::examples::apple {

namespace {

/** How long the main thread runs its loop between checks while it waits for a thread to end. */
constexpr CFTimeInterval kServiceSliceSeconds = 0.005;

}  // namespace

void runOnMainThreadSync(const std::function<void()>& task) {
    if ([NSThread isMainThread]) {
        task();
        return;
    }
    // The window backends pump the main run loop, so a block queued there runs at their next pass.
    const std::function<void()>* pending = &task;
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, ^{
      (*pending)();
      dispatch_semaphore_signal(done);
    });
    CFRunLoopWakeUp(CFRunLoopGetMain());
    dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
}

void postToMainThread(std::function<void()> task) {
    if ([NSThread isMainThread]) {
        task();
        return;
    }
    CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, ^{
      task();
    });
    CFRunLoopWakeUp(CFRunLoopGetMain());
}

void joinServicingMainThread(std::thread& thread) {
    if (!thread.joinable()) {
        return;
    }
    if (![NSThread isMainThread]) {
        thread.join();
        return;
    }

    std::atomic<bool> is_joined{false};
    std::thread joiner;
    try {
        joiner = std::thread([&thread, &is_joined] {
            thread.join();
            is_joined.store(true, std::memory_order_release);
            CFRunLoopWakeUp(CFRunLoopGetMain());
        });
    } catch (const std::system_error&) {
        // No thread to wait with; a render thread that is not waiting for the main thread still ends.
        thread.join();
        return;
    }
    while (!is_joined.load(std::memory_order_acquire)) {
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, kServiceSliceSeconds, true);
    }
    joiner.join();
}

}  // namespace vne::xwin::examples::apple
