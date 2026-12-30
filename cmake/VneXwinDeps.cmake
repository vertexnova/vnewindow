#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Internal dependencies: vnecommon, vnelogging and vneevents. Each one is taken from the parent project when it already
# defines the target, otherwise from deps/internal (vne_use_dep in vnecmake).
#
# Reads:  VNE_XWIN_LIB_TYPE, VNE_DEPS_INTERNAL_DIR, vne_xwin_align_wasm_memory_model()
# Sets:   VNE_XWIN_INSTALL_RPATH (top-level shared builds)

include(VneUseDep)

# The dependencies use the library type of vne::xwin, so that process-wide singletons (EventManager, InputManager)
# live in one module in Windows shared builds.
set(VNEEVENTS_LIB_TYPE "${VNE_XWIN_LIB_TYPE}" CACHE STRING "" FORCE)
set(VNE_LOGGING_LIB_TYPE "${VNE_XWIN_LIB_TYPE}" CACHE STRING "" FORCE)

# Variables set here are scoped to the function, so the options of the dependencies see them (CMP0077) while the cache
# keeps the values of this project and its parent. The exception is BUILD_EXAMPLES, which vnelogging writes to the cache;
# it is put back afterwards.
# In a top-level build the dependencies are installed with vnexwin, because its public headers include theirs. The
# installed shared libraries lie in one directory and look for each other there.
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR AND VNE_XWIN_LIB_TYPE STREQUAL "shared")
    if(APPLE)
        set(VNE_XWIN_INSTALL_RPATH "@loader_path")
    elseif(UNIX)
        set(VNE_XWIN_INSTALL_RPATH "$ORIGIN")
    endif()
endif()

function(_vnexwin_add_internal_deps)
    if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
        set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME vnexwin)
        if(DEFINED VNE_XWIN_INSTALL_RPATH)
            set(CMAKE_INSTALL_RPATH "${VNE_XWIN_INSTALL_RPATH}")
        endif()
    endif()

    set(_had_build_examples OFF)
    if(DEFINED CACHE{BUILD_EXAMPLES})
        set(_had_build_examples ON)
        set(_build_examples "$CACHE{BUILD_EXAMPLES}")
    endif()

    set(BUILD_TESTS OFF)
    set(BUILD_EXAMPLES OFF)
    set(ENABLE_DOXYGEN OFF)
    foreach(_name IN ITEMS common logging events)
        vne_use_dep(TARGET vne::${_name}
            SUBDIR "${VNE_DEPS_INTERNAL_DIR}/vne${_name}"
            BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/vne${_name}")
    endforeach()

    if(_had_build_examples)
        set_property(CACHE BUILD_EXAMPLES PROPERTY VALUE "${_build_examples}")
    else()
        unset(BUILD_EXAMPLES CACHE)
    endif()
endfunction()
_vnexwin_add_internal_deps()

vne_xwin_align_wasm_memory_model(vnecommon vnelogging vneevents)
