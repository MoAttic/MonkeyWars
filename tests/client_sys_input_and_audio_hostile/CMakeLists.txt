# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile input, lifecycle and boundary tests of the client, sys, input and audio units. No window, device or network.
# The audio and sys binaries are sweeps that run past the 100 ms bar of the fast layers, so they sit in slice.
if(NOT TARGET rw_engine)
    return()
endif()

function(hostile_test name)
    set(target test_hostile_${name})
    add_executable(${target} test_hostile_${name}.c ${ARGN})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests"
        "${PROJECT_SOURCE_DIR}/code/audio/tests" "${PROJECT_SOURCE_DIR}/code/input"
        "${PROJECT_SOURCE_DIR}/code/input/tests")
    rw_warnings(${target})
    add_test(NAME hostile_${name} COMMAND ${target})
    if(name STREQUAL "audio" OR name STREQUAL "sys")
        set_tests_properties(hostile_${name} PROPERTIES LABELS slice TIMEOUT 60)
    else()
        set_tests_properties(hostile_${name} PROPERTIES LABELS unit TIMEOUT 10)
    endif()
endfunction()

foreach(name audio client sys)
    hostile_test(${name})
    target_link_libraries(test_hostile_${name} PRIVATE rw_engine)
endforeach()
hostile_test(input "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
target_link_libraries(test_hostile_input PRIVATE "$<LINK_GROUP:RESCAN,rw_input,rw_sys>")
