# SPDX-License-Identifier: GPL-3.0-or-later
# The cached polygon normal of the collision regions, and the bounds of the visibility stream and of the model tables,
# run in the real game library.
foreach(name region_normal region_bounds)
    set(target test_${name})
    add_executable(${target} test_${name}.c)
    rw_warnings(${target})
    target_link_libraries(${target} PRIVATE rw_engine)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    add_test(NAME ${name} COMMAND ${target})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
