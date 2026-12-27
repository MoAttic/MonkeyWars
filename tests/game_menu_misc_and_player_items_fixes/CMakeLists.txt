# SPDX-License-Identifier: GPL-3.0-or-later
# The player item and profile state menu handlers against short texts, wide scores and absent or out of range players.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_game_menu_misc_and_player_items_fixes test_game_menu_misc_and_player_items_fixes.c)
rw_warnings(test_game_menu_misc_and_player_items_fixes)
target_include_directories(test_game_menu_misc_and_player_items_fixes PRIVATE "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_game_menu_misc_and_player_items_fixes PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_game_menu_misc_and_player_items_fixes PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_game_menu_misc_and_player_items_fixes PRIVATE rw_engine)
# The test stands in for the calls the handlers make, so its own calls win over the game's.
target_link_options(test_game_menu_misc_and_player_items_fixes PRIVATE -Wl,--allow-multiple-definition)
# One entry per case, read from the table of the source so none can be left out.
set(source "${CMAKE_CURRENT_SOURCE_DIR}/test_game_menu_misc_and_player_items_fixes.c")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
file(STRINGS "${source}" cases REGEX "^    CASE\\([a-z_]+\\),$")
foreach(line IN LISTS cases)
    string(REGEX REPLACE "^    CASE\\(([a-z_]+)\\),$" "\\1" case "${line}")
    set(name game_menu_misc_and_player_items_fixes_${case})
    add_test(NAME ${name} COMMAND test_game_menu_misc_and_player_items_fixes ${case})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
