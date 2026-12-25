# SPDX-License-Identifier: GPL-3.0-or-later
# The static lookup tables of the game: weapons, characters, arenas, trials, bots, sounds, pickups and ranks, their
# cross references and lookups, and one digest of all of them over poisoned state. Runs the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
set(target test_game_data_tables)
add_executable(${target} test_game_data_tables.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine)
add_test(NAME game_data_tables COMMAND ${target})
set_tests_properties(game_data_tables PROPERTIES LABELS unit TIMEOUT 10)
