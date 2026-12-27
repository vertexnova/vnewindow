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

#include "common/native_backend.h"

#include <gtest/gtest.h>

#include <string>

namespace vne::xwin::test {
namespace {

class X11PlatformTest : public NativeBackendTest {
   protected:
    void SetUp() override { connect(WindowAPI::eX11Window); }
};

TEST_F(X11PlatformTest, ClipboardKeepsUtf8) {
    if (!isBackendRequired(WindowAPI::eX11Window)) {
        GTEST_SKIP() << "would overwrite the user's clipboard; set VNE_XWIN_REQUIRE_BACKENDS=x11 to run it";
    }
    const std::string text = "caf\xC3\xA9 \xE2\x82\xAC";
    manager_->setClipboardText(text);
    EXPECT_EQ(manager_->getClipboardText(), text);
}

}  // namespace
}  // namespace vne::xwin::test
