# SPDX-License-Identifier: GPL-3.0-or-later
# Repeat runs of code/client, code/sys and code/assets give bit identical digests over poisoned heap and stack.
if(NOT TARGET rw_engine OR NOT TARGET rage_install)
    return()
endif()

foreach(area client sys assets)
    set(target determinism_${area})
    add_executable(${target} test_${area}_determinism.c)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests"
        "${PROJECT_SOURCE_DIR}")
    target_compile_definitions(${target} PRIVATE _GNU_SOURCE)
    target_link_libraries(${target} PRIVATE rw_engine)
    rw_warnings(${target})
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
target_link_libraries(determinism_assets PRIVATE rage_install)
