# SPDX-License-Identifier: GPL-3.0-or-later
# The confirm of the team wheel over a player, a pad and a settings record of the test. The linker drops the rest of the unit.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    return()
endif()
add_executable(test_team_confirm test_team_confirm.c
    "${PROJECT_SOURCE_DIR}/code/game/src/AI/CTEAMSELECT/CTEAMSELECT_UPDATETEAMCHOICEINPUT.c")
target_include_directories(test_team_confirm PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_team_confirm PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_team_confirm PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_team_confirm PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_team_confirm PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_team_confirm PRIVATE -Wl,--gc-sections)
add_test(NAME team_confirm COMMAND test_team_confirm)
set_tests_properties(team_confirm PROPERTIES LABELS unit TIMEOUT 10)
