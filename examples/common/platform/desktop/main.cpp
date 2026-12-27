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
 * Desktop entry point (macOS, Windows, Linux). vne_add_example() adds this file to every desktop
 * example, so an example source defines createExample() and no main().
 */

#include "common/example.h"
#include "common/example_runner.h"

int main() {
    vne::xwin::examples::ExampleRunner runner{createExample()};
    if (!runner.initialize()) {
        return 1;
    }
    return runner.run();
}
