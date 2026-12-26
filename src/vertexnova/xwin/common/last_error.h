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

/** @file last_error.h Feeds WindowFactory::getLastError(). */

#include <string>

namespace vne::xwin {

void setLastError(std::string message);

}  // namespace vne::xwin
