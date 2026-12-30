# SPDX-License-Identifier: GPL-3.0-or-later
# The new cheat line at a round start: the real round preview and level transition with the message recorded.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(option_notice_units "${game}/ENGINE/SCENE/SCENE_SAMPLEVOLUMELIGHTING.c"
    "${game}/OVLGAME/SCENE/SCENE_BUILDPLACEDACTORS.c" "${game}/DATA/ENEMY/ENEMY/G_EMACTEXT.c"
    "${game}/DATA/NATIVE/game_values.c" "${game}/FIGHTER/SPAWN_CHOICE.c"
    "${game}/FIGHTER/SPAWN_CROWD.c")
set_source_files_properties(${option_notice_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_option_notice test_option_notice.c "${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_rng.c" ${option_notice_units})
target_compile_features(test_option_notice PRIVATE c_std_23)
target_include_directories(test_option_notice PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_option_notice PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_option_notice PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_option_notice PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_option_notice PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_option_notice PRIVATE -Wl,--gc-sections)
target_link_libraries(test_option_notice PRIVATE motech_core motech_render m)
add_test(NAME option_notice COMMAND test_option_notice)
set_tests_properties(option_notice PROPERTIES LABELS unit TIMEOUT 10)
