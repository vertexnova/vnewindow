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

/**
 * @file main_thread.h
 *
 * Main-thread hops for the Apple GL backends. AppKit and UIKit objects belong to the main thread,
 * while a context may live on a render thread.
 */

#include <functional>

namespace vne::xwin::examples::apple {

/**
 * @brief Runs @p task on the main thread and waits for it; on the main thread it runs at once.
 *
 * The task goes through the main run loop in its common modes, so it also runs during a live
 * resize. The main thread has to keep that loop turning while a caller waits: when it waits for
 * such a caller, it does so with serviceMainThreadUntil().
 *
 * @threadsafe Callable from any thread.
 */
void runOnMainThreadSync(const std::function<void()>& task);

/**
 * @brief Runs @p task on the main thread: at once when called there, otherwise later, without waiting.
 *
 * @threadsafe Callable from any thread.
 */
void postToMainThread(std::function<void()> task);

/**
 * @brief Returns once @p is_done() is true. On the main thread the run loop keeps turning
 *        meanwhile, so a thread waiting in runOnMainThreadSync() can go on; elsewhere it only waits.
 * @param is_done Read repeatedly from the calling thread; it has to become true for this to return.
 */
void serviceMainThreadUntil(const std::function<bool()>& is_done);

}  // namespace vne::xwin::examples::apple
