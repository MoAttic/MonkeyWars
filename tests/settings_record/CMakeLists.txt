# SPDX-License-Identifier: GPL-3.0-or-later
# The words of the settings and session records have one home: every unit that reads or writes one shares it with the others.

# The menu rows, the player defaults, the video mode, the level preview and the simple objects run in the real game library.
add_executable(test_settings_menu test_settings_menu.c)
rw_warnings(test_settings_menu)
target_link_libraries(test_settings_menu PRIVATE rw_engine)

# The attract run drives the real session units and records the engine calls. Their other functions go with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(attract_units "${game}/ENGINE/GAMEFLOW/DRAWSESSIONWITHATTRACTTIMEOUT.c" "${game}/ENGINE/GAMEFLOW/UPDATEGAMEMODE.c"
    "${game}/OVLGAME/PLAYER/PLAYER_RESETPLAYERFORROUND.c" "${game}/DATA/NATIVE/game_values.c")
set_source_files_properties(${attract_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_settings_attract test_settings_attract.c ${attract_units}
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_showcase.c")
target_link_libraries(test_settings_attract PRIVATE motech_core motech_render rw_modes m)
target_compile_options(test_settings_attract PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections)
target_link_options(test_settings_attract PRIVATE -Wl,--gc-sections)
if(RAGE_SANITIZERS)
    target_compile_options(test_settings_attract PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_settings_attract PRIVATE -fsanitize=address,undefined)
endif()

foreach(name settings_menu settings_attract)
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(test_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
