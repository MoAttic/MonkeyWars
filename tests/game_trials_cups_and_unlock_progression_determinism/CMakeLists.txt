# SPDX-License-Identifier: GPL-3.0-or-later
# Trial and cup progression, unlocks, card persistence and determinism over the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
set(target test_game_trials_cups_and_unlock_progression_determinism)
add_executable(${target} test_main.c progression_fixture.c test_progression.c test_unlocks.c
    test_persistence.c test_determinism.c test_hidden_modes.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own units.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types
    -Werror=implicit-function-declaration -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine)
# The test stands in for the level pack, the screen stack and the start of a match, so its own calls win over the game's.
target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
foreach(group progression unlocks persistence determinism hidden_modes)
    add_test(NAME game_${group}_progression_rules COMMAND ${target} ${group})
    set_tests_properties(game_${group}_progression_rules PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
