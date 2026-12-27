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

#include "common/gl/gl_info.h"

#include "common/example_log.h"
#include "common/gl/gl_api.h"

namespace vne::xwin::examples {

namespace {

const char* glText(GLenum name) {
    const auto* text = reinterpret_cast<const char*>(glGetString(name));
    return text != nullptr ? text : "unknown";
}

}  // namespace

void logGlRenderer() {
    VNE_LOG_INFO << "[GL] " << glText(GL_RENDERER) << " | " << glText(GL_VERSION);
}

}  // namespace vne::xwin::examples
