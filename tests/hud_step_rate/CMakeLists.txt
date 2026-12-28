# SPDX-License-Identifier: GPL-3.0-or-later
# The HUD mover, screen message, toggle menu, status gauge and recoil kick keep their time when frames are built twice as
# often, over the real game units of rw_engine.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_hud_step_rate test_hud_step_rate.c)
target_compile_features(test_hud_step_rate PRIVATE c_std_23)
target_include_directories(test_hud_step_rate PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_hud_step_rate PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_hud_step_rate PRIVATE -fno-strict-aliasing -UNDEBUG -Wall -Wextra -Werror
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_hud_step_rate PRIVATE rw_engine)
# The test's draw recorders and stand ins win over the copies in rw_game.
target_link_options(test_hud_step_rate PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME hud_step_rate COMMAND test_hud_step_rate)
set_tests_properties(hud_step_rate PROPERTIES LABELS unit TIMEOUT 10)
