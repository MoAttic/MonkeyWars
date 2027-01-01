# SPDX-License-Identifier: GPL-3.0-or-later
# The turning models of the loadout and arena pages land on the page box at every window shape. The real model unit and the
# real frontend data run. The page box, the screen stack, the model draw and the arena scene are faked.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(units
    "${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/MENU/MODELS/MENU_MODELS.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/DATA/NATIVE/frontend.c"
    "${PROJECT_SOURCE_DIR}/code/ui/preview_bay.c"
    "${PROJECT_SOURCE_DIR}/code/ui/preview_shape.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/bay_view.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/trial_drawer.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_frame.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_steel.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_strap.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/steel_tile.c"
    "${PROJECT_SOURCE_DIR}/code/ui/weapon_icon.c"
    "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_icons.c")
set_source_files_properties(${units} PROPERTIES COMPILE_OPTIONS "-w")
set_source_files_properties("${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c" PROPERTIES COMPILE_DEFINITIONS NO_RUN_MAP)
add_executable(test_menu_models test_menu_models.c ${units})
target_compile_features(test_menu_models PRIVATE c_std_23)
target_include_directories(test_menu_models PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/ui")
target_compile_definitions(test_menu_models PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# Only the functions the test reaches are linked: the rest of the game units is dropped with the sections.
target_compile_options(test_menu_models PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(APPLE)
    target_link_options(test_menu_models PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_menu_models PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(test_menu_models PRIVATE motech_core motech_pack motech_ui motech_render motech_input motech_viewport m)
add_test(NAME menu_models COMMAND test_menu_models)
set_tests_properties(menu_models PROPERTIES LABELS unit TIMEOUT 10)
