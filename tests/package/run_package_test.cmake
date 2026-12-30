#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Installs the component vnexwin into an empty directory, then builds and runs the consumer project against it.
#
#   cmake -DBUILD_DIR=<build> -DWORK_DIR=<dir> -DCONFIG=<config> [-DGENERATOR=<name>] [-DPLATFORM=<name>]
#         [-DC_COMPILER=<path>] [-DCXX_COMPILER=<path>] [-DCXX_FLAGS=<flags>] [-DPREFIX=<dir>]
#         -P run_package_test.cmake
#
# With PREFIX the installed tree there is tested and nothing is installed.

function(run)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE _result)
    if(NOT _result EQUAL 0)
        list(JOIN ARGN " " _command)
        message(FATAL_ERROR "Failed (${_result}): ${_command}")
    endif()
endfunction()

if(NOT WORK_DIR OR NOT CONFIG)
    message(FATAL_ERROR "WORK_DIR and CONFIG are required.")
endif()

get_filename_component(WORK_DIR "${WORK_DIR}" REALPATH)
if(PREFIX)
    get_filename_component(PREFIX "${PREFIX}" REALPATH)
    string(FIND "${PREFIX}/" "${WORK_DIR}/consumer/" _overlap)
    if(_overlap EQUAL 0)
        message(FATAL_ERROR "PREFIX must not be in ${WORK_DIR}/consumer, which is deleted.")
    endif()
endif()

file(REMOVE_RECURSE "${WORK_DIR}/consumer")
if(NOT PREFIX)
    set(PREFIX "${WORK_DIR}/install")
    file(REMOVE_RECURSE "${PREFIX}")
    run(${CMAKE_COMMAND} --install "${BUILD_DIR}" --config ${CONFIG} --component vnexwin --prefix "${PREFIX}")
endif()

# The package must not contain private headers.
foreach(_private IN ITEMS common platform event_emitter.h config.h)
    if(EXISTS "${PREFIX}/include/vertexnova/xwin/${_private}")
        message(FATAL_ERROR "Private header installed: vertexnova/xwin/${_private}")
    endif()
endforeach()

set(_options "-DCMAKE_PREFIX_PATH=${PREFIX}" "-DCMAKE_BUILD_TYPE=${CONFIG}")
if(GENERATOR)
    list(APPEND _options -G "${GENERATOR}")
endif()
if(PLATFORM)
    list(APPEND _options -A "${PLATFORM}")
endif()
if(C_COMPILER)
    list(APPEND _options "-DCMAKE_C_COMPILER=${C_COMPILER}")
endif()
if(CXX_COMPILER)
    list(APPEND _options "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}")
endif()
if(CXX_FLAGS)
    list(APPEND _options "-DCMAKE_CXX_FLAGS=${CXX_FLAGS}")
endif()
run(${CMAKE_COMMAND} -S "${CMAKE_CURRENT_LIST_DIR}" -B "${WORK_DIR}/consumer" ${_options})
run(${CMAKE_COMMAND} --build "${WORK_DIR}/consumer" --config ${CONFIG})
run(${CMAKE_COMMAND} -E chdir "${WORK_DIR}/consumer" ${CMAKE_CTEST_COMMAND} -C ${CONFIG} --output-on-failure)
