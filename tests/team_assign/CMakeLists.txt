# SPDX-License-Identifier: GPL-3.0-or-later
# The team of each fighter: the real TEAM_ASSIGN.c over a settings record and join requests of the test.
add_executable(test_team_assign test_team_assign.c
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/TEAM_ASSIGN/TEAM_ASSIGN.c")
target_compile_features(test_team_assign PRIVATE c_std_23)
target_include_directories(test_team_assign PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_team_assign PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_team_assign PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_team_assign PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_team_assign PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_team_assign PRIVATE -Wl,--gc-sections)
target_link_libraries(test_team_assign PRIVATE motech_core motech_ui motech_render motech_input)
add_test(NAME team_assign COMMAND test_team_assign)
set_tests_properties(team_assign PROPERTIES LABELS unit TIMEOUT 10)
