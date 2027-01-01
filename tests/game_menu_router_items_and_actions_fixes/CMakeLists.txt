# SPDX-License-Identifier: GPL-3.0-or-later
# Bounds and edge checks of the menu router, the row actions and the item units. The real units run and only the functions
# the test reaches are linked. The screen stack, the player pages and the scene are faked.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(menu "${PROJECT_SOURCE_DIR}/code/game/src/MENU")
set(units
    "${menu}/ROUTER/ROUTER.c"
    "${menu}/PLAYER/PLAYER_ACTION.c"
    "${menu}/SETTINGS/SETTINGS_ACTION.c"
    "${menu}/TITLE/MENU_TITLEACTION.c"
    "${menu}/MODELS/MENU_MODELS.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/bay_view.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/trial_drawer.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_frame.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_steel.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_strap.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/steel_tile.c"
    "${PROJECT_SOURCE_DIR}/code/ui/weapon_icon.c"
    "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_icons.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/support_state.c"
    "${menu}/OPTIONSCENE/OPTIONSCENE.c"
    "${menu}/ITEMS/GAME/ITEMS_SETDEFAULTPLAYERNAME.c"
    "${menu}/ITEMS/BOUND/BOUND.c"
    "${menu}/ITEMS/BATCH/BATCH.c"
    "${menu}/ITEMS/POOLS/POOLS.c"
    "${menu}/ITEMS/SCENE/SCENE.c")
set_source_files_properties(${units} PROPERTIES COMPILE_OPTIONS "-w")
set(target test_game_menu_router_items_and_actions_fixes)
add_executable(${target} test_game_menu_router_items_and_actions_fixes.c "${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c"
    ${units})
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/ui")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(APPLE)
    target_link_options(${target} PRIVATE -Wl,-dead_strip)
else()
    target_link_options(${target} PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(${target} PRIVATE rw_modes motech_core motech_pack motech_ui motech_render motech_input motech_viewport m)
if(RAGE_SANITIZERS AND NOT MSVC)
    # The real units are instrumented too, and a finding of UndefinedBehaviorSanitizer fails the test.
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=undefined
        -fno-omit-frame-pointer -fno-pie)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined -no-pie)
endif()
add_test(NAME game_menu_router_items_and_actions_fixes COMMAND ${target})
set_tests_properties(game_menu_router_items_and_actions_fixes PROPERTIES LABELS unit TIMEOUT 10)
