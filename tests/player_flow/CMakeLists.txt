# SPDX-License-Identifier: GPL-3.0-or-later
# The three screens that choose the players, from the main menu for Quickmatch, Create Match and the Trials and back again. The real
# router, pages and Player Select of the game library run. Only the screen stack, character select and the match start are faked.
if(NOT TARGET rw_engine)
    return()
endif()
set(target test_player_flow)
add_executable(${target} test_player_flow.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(${target} PRIVATE -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine)
# The stand ins of the test win over the units of the game library.
target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME player_flow COMMAND ${target})
set_tests_properties(player_flow PROPERTIES LABELS unit TIMEOUT 10)
