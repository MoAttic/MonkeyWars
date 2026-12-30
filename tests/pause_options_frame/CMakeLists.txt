# SPDX-License-Identifier: GPL-3.0-or-later
# The pages of Options and of Controls as the pause menu and the main menu lay them out, over the real game library with its
# screen registry, router and pause. Only the loadout of the player and the snapshot of the match are faked.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_pause_options_frame test_pause_options_frame.c)
rw_warnings(test_pause_options_frame)
target_include_directories(test_pause_options_frame PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_pause_options_frame PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_pause_options_frame PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_pause_options_frame PRIVATE rw_engine m)
# The test stands in for the data it fakes and keeps each definition a slice registers.
target_link_options(test_pause_options_frame PRIVATE -Wl,--allow-multiple-definition -Wl,--wrap=UI_ScreenRegister)
add_test(NAME pause_options_frame COMMAND test_pause_options_frame)
set_tests_properties(pause_options_frame PROPERTIES LABELS unit TIMEOUT 10)
