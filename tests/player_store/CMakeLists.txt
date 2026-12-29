# SPDX-License-Identifier: GPL-3.0-or-later
# Where the progress of a player goes after each kind of match, over the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_player_store test_player_store.c)
rw_warnings(test_player_store)
target_include_directories(test_player_store PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_player_store PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_player_store PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_player_store PRIVATE rw_engine)
# The test stands in for the card, the shelf and the packs, so its own calls win over the game's.
target_link_options(test_player_store PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME player_store COMMAND test_player_store)
set_tests_properties(player_store PROPERTIES LABELS unit TIMEOUT 10)
