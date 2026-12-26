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

/** @file win32_system_function.h Functions of system libraries that may be missing. */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace vne::xwin {

/**
 * @brief Looks up a function that older Windows versions do not have.
 *
 * Loads from the system directory only, so a file of the same name beside the application is never
 * picked up. The library stays loaded, as the returned pointer refers into it.
 * @return nullptr if the library or the function is missing.
 */
template<typename Function>
[[nodiscard]] Function systemFunction(const wchar_t* library, const char* name) noexcept {
    const HMODULE module = LoadLibraryExW(library, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (module == nullptr) {
        return nullptr;
    }
    return reinterpret_cast<Function>(reinterpret_cast<void*>(GetProcAddress(module, name)));
}

}  // namespace vne::xwin
