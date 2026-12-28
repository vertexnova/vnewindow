#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# API documentation target vnexwin_doc_doxygen (top-level builds with ENABLE_DOXYGEN=ON), from docs/doxyfile.in.
# scripts/generate-docs.sh configures with -DENABLE_DOXYGEN=ON and builds this target.
# A parent project that sets ENABLE_DOXYGEN for its own documentation does not get this target.

if(ENABLE_DOXYGEN AND CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    find_package(Doxygen QUIET OPTIONAL_COMPONENTS dot)
    if(Doxygen_FOUND)
        set(DOXYGEN_OUT ${CMAKE_BINARY_DIR}/doxyfile)
        set(DOXYGEN_HAVE_DOT ${DOXYGEN_DOT_FOUND})
        configure_file(${PROJECT_SOURCE_DIR}/docs/doxyfile.in ${DOXYGEN_OUT} @ONLY)
        add_custom_target(vnexwin_doc_doxygen ALL
            COMMAND ${DOXYGEN_EXECUTABLE} ${DOXYGEN_OUT}
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMENT "Generating API documentation with Doxygen"
            VERBATIM
        )
        message(STATUS "Doxygen target: vnexwin_doc_doxygen")
    else()
        message(STATUS "Doxygen not found. Install doxygen to build documentation.")
    endif()
endif()
