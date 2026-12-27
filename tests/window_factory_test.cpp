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

#include "vertexnova/xwin/window_factory.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

namespace vne::xwin {
namespace {

constexpr WindowAPI kAllApis[] = {WindowAPI::eNullWindow,
                                  WindowAPI::eWin32Window,
                                  WindowAPI::eCocoaWindow,
                                  WindowAPI::eX11Window,
                                  WindowAPI::eWaylandWindow,
                                  WindowAPI::eIosUikitWindow,
                                  WindowAPI::eAndroidSurfaceWindow,
                                  WindowAPI::eWasmWindow};

bool isBuilt(WindowAPI api) {
    const std::vector<WindowAPI> built = WindowFactory::getAvailableWindowAPIs();
    return std::find(built.begin(), built.end(), api) != built.end();
}

TEST(WindowFactoryTest, NullBackendIsAlwaysAvailable) {
    EXPECT_TRUE(isBuilt(WindowAPI::eNullWindow));

    const auto manager = WindowFactory::createWindowManager(WindowAPI::eNullWindow);

    ASSERT_NE(manager, nullptr);
    EXPECT_TRUE(manager->isInitialized());
    EXPECT_EQ(manager->getWindowAPI(), WindowAPI::eNullWindow);
    EXPECT_TRUE(WindowFactory::getLastError().empty());
}

TEST(WindowFactoryTest, DefaultBackendIsBuilt) {
    EXPECT_TRUE(isBuilt(WindowFactory::getDefaultWindowAPI()));
}

TEST(WindowFactoryTest, BackendThatIsNotBuiltReturnsNullAndSaysWhich) {
    for (const WindowAPI api : kAllApis) {
        if (!isBuilt(api)) {
            EXPECT_EQ(WindowFactory::createWindowManager(api), nullptr);
            EXPECT_NE(WindowFactory::getLastError().find(toString(api)), std::string::npos);
        }
    }
}

TEST(WindowFactoryTest, SuccessClearsTheLastError) {
    EXPECT_EQ(WindowFactory::createWindowManager(static_cast<WindowAPI>(-1)), nullptr);
    EXPECT_FALSE(WindowFactory::getLastError().empty());

    EXPECT_NE(WindowFactory::createWindowManager(WindowAPI::eNullWindow), nullptr);
    EXPECT_TRUE(WindowFactory::getLastError().empty());
}

TEST(WindowFactoryTest, BuildInfoNamesTheVersionAndEveryBackend) {
    const std::string info = WindowFactory::getBuildInfo();
    ASSERT_FALSE(WindowFactory::getVersion().empty());
    EXPECT_NE(info.find(WindowFactory::getVersion()), std::string::npos);
    for (const WindowAPI api : WindowFactory::getAvailableWindowAPIs()) {
        EXPECT_NE(info.find(toString(api)), std::string::npos);
    }
}

}  // namespace
}  // namespace vne::xwin
