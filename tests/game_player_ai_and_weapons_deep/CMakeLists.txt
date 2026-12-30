# SPDX-License-Identifier: GPL-3.0-or-later
# Player, bot and weapon helpers of the real game library at their edges and at 1 Hz, 37 Hz and 984 Hz frame steps.
if(NOT TARGET rw_engine)
    return()
endif()
foreach(name player_and_bot_ai_edges weapons_fire_and_falloff_edges)
    add_executable(test_${name} test_${name}.c "${PROJECT_SOURCE_DIR}/tests/rapid_swaps/rapid_swaps.c")
    rw_warnings(test_${name})
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(test_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(test_${name} PRIVATE rw_engine)
    # The tests count the calls a helper makes and choose its random draw, so their own calls win over the game's.
    target_link_options(test_${name} PRIVATE -Wl,--allow-multiple-definition)
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
