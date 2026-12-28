# SPDX-License-Identifier: GPL-3.0-or-later
# The input of humans and bots as MoTech move commands. Runs the real game library.
add_executable(test_player_command test_player_command.c)
rw_warnings(test_player_command)
target_include_directories(test_player_command PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_player_command PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_player_command PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_player_command PRIVATE rw_engine)
add_test(NAME player_command COMMAND test_player_command)
set_tests_properties(player_command PROPERTIES LABELS unit TIMEOUT 10)
