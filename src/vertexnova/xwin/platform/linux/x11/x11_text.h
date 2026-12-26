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

/** @file x11_text.h Xlib speaks Latin-1 where the public API speaks UTF-8. */

#include <string>
#include <string_view>

namespace vne::xwin {

[[nodiscard]] std::string utf8FromLatin1(std::string_view latin1);

/** @brief Characters outside Latin-1 become '?'. */
[[nodiscard]] std::string latin1FromUtf8(std::string_view utf8);

}  // namespace vne::xwin
