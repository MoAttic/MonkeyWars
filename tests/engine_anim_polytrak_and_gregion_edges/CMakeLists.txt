# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile and boundary inputs for the animation, region, visibility, lighting and pool code, run in the game library.
foreach(area anim_clip polytrak region_visdata lighting_pool)
    set(test engine_edges_${area})
    add_executable(test_${test} test_${area}_edges.c)
    rw_warnings(test_${test})
    target_link_libraries(test_${test} PRIVATE rw_engine)
    target_include_directories(test_${test} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${test} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the tests' own units.
    target_compile_options(test_${test} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    add_test(NAME ${test} COMMAND test_${test})
    set_tests_properties(${test} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
