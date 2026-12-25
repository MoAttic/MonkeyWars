# SPDX-License-Identifier: GPL-3.0-or-later
# Edge and hostile input tests of the GAMECORE, ONSCRN, ITEMMENU, SYSTEM and WEAPONS units: the real units run over a
# recording renderer and resource loader.
cmake_minimum_required(VERSION 3.28)
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(eu_units
    "${game}/GAMECORE/GAMECORE/G_GAMECORETRAILINGBYTESBLOCK2.c"
    "${game}/GAMECORE/GAMECORE/G_GAMECORETRAILINGBYTESBLOCK3.c"
    "${game}/SYSTEM/SYSTEM/G_SYSTEMTRAILINGBYTES.c"
    "${game}/SYSTEM/SYSTEM/G_SYSTEMTRAILINGBYTESBLOCK3.c"
    "${game}/ITEMMENU/G_ITEMMENUTRAILINGBYTES.c")
set(units
    "${game}/ITEMMENU/ITEMMENU.c"
    "${game}/ITEMMENU/G_SYSTEMBOOTDONETEXT.c"
    "${game}/ONSCRN/G_ONSCRN1WORDS1.c"
    "${game}/ONSCRN/HUD_DRAW.c"
    "${game}/ONSCRN/ONSCREEN_DRAWSCALEDINTENSITYTEXTURE_DATA.c"
    "${game}/ONSCRN/ONSCREEN_DRAWSCALEDMASKEDIMAGE.c"
    "${game}/ONSCRN/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.c"
    "${game}/ONSCRN/ONSCREEN_DRAWTEXTGLYPHS.c"
    "${game}/ONSCRN/ONSCRN.c"
    "${game}/ONSCRN/PICKUP_DRAWSCALEDINTENSITYTILEGRID.c"
    "${game}/ONSCRN/TEXT_DRAWTILEGRID.c"
    "${game}/WEAPONS/AMMO/AMMO.c")
set_source_files_properties(${units} ${eu_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
set_property(SOURCE ${eu_units} APPEND PROPERTY COMPILE_DEFINITIONS VERSION_EU VERSION_EU_X)
set(sources test_main.c test_hud.c test_onscrn.c test_itemmenu.c test_data.c)
set_source_files_properties(${sources} PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
set(target test_gamecore_onscrn_itemmenu_and_system_edges)
add_executable(${target} ${sources} ${units} ${eu_units})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all
        -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
target_link_libraries(${target} PRIVATE motech_core motech_interp m)
add_test(NAME gamecore_onscrn_itemmenu_and_system_edges COMMAND ${target})
set_tests_properties(gamecore_onscrn_itemmenu_and_system_edges PROPERTIES LABELS unit TIMEOUT 30)
