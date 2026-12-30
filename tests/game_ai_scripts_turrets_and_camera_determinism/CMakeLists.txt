# SPDX-License-Identifier: GPL-3.0-or-later
# Bit for bit repeats of the camera, the bots and turrets and the match records at odd surface sizes and tick rates. The
# real game library runs. The tests stand in for the level, the collision world and the draws.
if(NOT TARGET rw_engine)
    return()
endif()
foreach(area camera ai rules)
    set(target "test_game_determinism_${area}")
    add_executable(${target} "test_${area}_determinism.c"
        "${PROJECT_SOURCE_DIR}/tests/rapid_swaps/rapid_swaps.c")
    rw_warnings(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine)
    # The fakes of a test win over the game's own calls.
    target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
    add_test(NAME game_determinism_${area} COMMAND ${target})
    set_tests_properties(game_determinism_${area} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
