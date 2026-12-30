# SPDX-License-Identifier: GPL-3.0-or-later
# The readers of the special player models, run in the real game library against its real table.
add_executable(test_player_special_models test_player_special_models.c)
rw_warnings(test_player_special_models)
target_link_libraries(test_player_special_models PRIVATE rw_engine)
# The test draws a player without a level, so these calls of the game come to it.
foreach(symbol IN ITEMS G_SoundFlat Gobjinst_DrawVisibleCachedActor Gobjinst_GetActorHeight Scene_ChangeInstanceModel
        Scene_SampleWorldLighting)
    target_link_options(test_player_special_models PRIVATE "LINKER:--wrap=${symbol}")
endforeach()
target_include_directories(test_player_special_models PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_player_special_models PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_player_special_models PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
add_test(NAME player_special_models COMMAND test_player_special_models)
set_tests_properties(player_special_models PROPERTIES LABELS unit TIMEOUT 10)
