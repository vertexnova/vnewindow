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

/** @file null_backend.h Fixture base for tests that need any window, but no window system. */

#include "vertexnova/xwin/window_factory.h"

#include "common/event_recorder.h"

#include <gtest/gtest.h>

#include <memory>

namespace vne::xwin::test {

class NullBackendTest : public ::testing::Test {
   protected:
    void SetUp() override { ASSERT_NE(manager_, nullptr) << WindowFactory::getLastError(); }

    EventRecorder recorder_;
    std::shared_ptr<WindowManager> manager_ = WindowFactory::createWindowManager(WindowAPI::eNullWindow);
};

}  // namespace vne::xwin::test
