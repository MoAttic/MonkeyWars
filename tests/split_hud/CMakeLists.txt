# SPDX-License-Identifier: GPL-3.0-or-later
# The match HUD and the weapon wheel of one player's view in all six split screen combos, on a 16:9 and a 4:3 frame.
# test_split_hud reads the header only layout. test_split_wheel runs the real weapon wheel on recording draws, test_player_overlay
# the real overlay of a fallen player in matches of 1 to 16 views.
set(split_units "${PROJECT_SOURCE_DIR}/code/qcommon/com_split.c" "${PROJECT_SOURCE_DIR}/code/qcommon/com_seat.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_surface.c")

add_executable(test_split_hud test_split_hud.c ${split_units})
target_include_directories(test_split_hud PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_options(test_split_hud PRIVATE -idirafter "${PROJECT_SOURCE_DIR}/code/game/include" -Wall -Wextra -Werror)
target_link_libraries(test_split_hud PRIVATE motech_viewport m)
add_test(NAME split_hud COMMAND test_split_hud)
set_tests_properties(split_hud PROPERTIES LABELS unit TIMEOUT 10)

set(game "${PROJECT_SOURCE_DIR}/code/game/src")

# The HUD movers, status gauges and image table of the real on screen units. The draws they reach are recorded.
set(onscreen_units "${game}/ONSCRN/ONSCRN.c" "${game}/ONSCRN/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.c"
    "${game}/ENGINE/GAMEFLOW/AUTHORED_FRAME.c" "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_arsenal.c")
set_source_files_properties(${onscreen_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_onscreen test_onscreen.c ${onscreen_units})
target_include_directories(test_onscreen PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_onscreen PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_onscreen PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_onscreen PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_onscreen PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_onscreen PRIVATE -Wl,--gc-sections)
target_link_libraries(test_onscreen PRIVATE motech_core motech_render m)
add_test(NAME split_hud_onscreen COMMAND test_onscreen)
set_tests_properties(split_hud_onscreen PROPERTIES LABELS unit TIMEOUT 10)

set(wheel_units "${game}/AI/CTEAMSELECT/CTEAMSELECT.c")
set_source_files_properties(${wheel_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w")
add_executable(test_split_wheel test_split_wheel.c ${wheel_units} ${split_units}
    "${game}/ENGINE/GAMEFLOW/AUTHORED_FRAME.c")
target_include_directories(test_split_wheel PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_split_wheel PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C)
target_compile_options(test_split_wheel PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_split_wheel PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_split_wheel PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_split_wheel PRIVATE -Wl,--gc-sections)
target_link_libraries(test_split_wheel PRIVATE motech_viewport motech_core motech_render rw_modes m)
add_test(NAME split_wheel COMMAND test_split_wheel)
set_tests_properties(split_wheel PROPERTIES LABELS unit TIMEOUT 10)

set(overlay_units "${game}/MENU/OVERLAY/PLAYER_OVERLAY.c" "${game}/DATA/NATIVE/menu_values.c")
set_source_files_properties(${overlay_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_player_overlay test_player_overlay.c ${overlay_units} ${split_units}
    "${game}/ENGINE/GAMEFLOW/AUTHORED_FRAME.c")
target_include_directories(test_player_overlay PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_player_overlay PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_player_overlay PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_player_overlay PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_player_overlay PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_player_overlay PRIVATE -Wl,--gc-sections)
target_link_libraries(test_player_overlay PRIVATE motech_viewport motech_core motech_render m)
add_test(NAME player_overlay COMMAND test_player_overlay)
set_tests_properties(player_overlay PROPERTIES LABELS unit TIMEOUT 10)
