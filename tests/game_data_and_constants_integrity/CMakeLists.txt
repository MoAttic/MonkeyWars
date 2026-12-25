# SPDX-License-Identifier: GPL-3.0-or-later
# The shipped data tables and the frontend lookups of the real game library, at and past the ends of their indices.
if(NOT TARGET rw_engine)
    return()
endif()
foreach(name data_tables_and_pickup_integrity frontend_setup_and_stage_edges)
    set(target test_${name})
    add_executable(${target} ${target}.c)
    rw_warnings(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine)
    add_test(NAME ${name} COMMAND ${target})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
