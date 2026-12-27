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

#include <chrono>
#include <thread>
#include <utility>

#import <CoreFoundation/CoreFoundation.h>
#import <Foundation/Foundation.h>

namespace vne::xwin::examples::apple {

namespace {

/** How long the main thread runs its loop between two checks of the condition. */
constexpr CFTimeInterval kServiceSliceSeconds = 0.005;

/** How long another thread sleeps between two checks of the condition. */
constexpr std::chrono::milliseconds kWaitSlice{1};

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

void serviceMainThreadUntil(const std::function<bool()>& is_done) {
    const bool is_main = [NSThread isMainThread];
    while (!is_done()) {
        if (is_main) {
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, kServiceSliceSeconds, true);
        } else {
            std::this_thread::sleep_for(kWaitSlice);
        }
    }
}

}  // namespace vne::xwin::examples::apple
