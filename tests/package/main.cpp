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

/* Uses an installed vnexwin: its headers, those of vneevents, and symbols of both libraries. */

#include <vertexnova/events/events.h>
#include <vertexnova/xwin/window_factory.h>

#include <iostream>

int main() {
    const auto manager = vne::xwin::WindowFactory::createWindowManager(vne::xwin::WindowAPI::eNullWindow);
    const auto window = manager ? manager->openWindow("package test", 64U, 48U) : nullptr;
    if (!window || window->getWidth() != 64U) {
        std::cerr << "No window: " << vne::xwin::WindowFactory::getLastError() << '\n';
        return 1;
    }
    manager->processEvents();
    vne::events::EventManager::instance().processEvents();
    std::cout << vne::xwin::WindowFactory::getBuildInfo() << '\n';
    return 0;
}
