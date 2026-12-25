# SPDX-License-Identifier: GPL-3.0-or-later
# The pen advance of a line of game text: the real line measure over the real cartridge advance table.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(glyph_advance_units "${game}/ONSCRN/ONSCREEN_DRAWTEXTGLYPHS.c" "${game}/MENU/PAK/MENU/MENU_CREATEMENUFROMTEMPLATE.c")
set_source_files_properties(${glyph_advance_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_glyph_advance test_glyph_advance.c ${glyph_advance_units})
rw_warnings(test_glyph_advance)
target_include_directories(test_glyph_advance PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_glyph_advance PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_glyph_advance PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_glyph_advance PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_glyph_advance PRIVATE -fsanitize=address,undefined)
endif()
# The test calls the measure alone, so the sections of the menu and draw code around it leave the link.
target_link_options(test_glyph_advance PRIVATE -Wl,--gc-sections)
target_link_libraries(test_glyph_advance PRIVATE motech_core motech_render m)
add_test(NAME glyph_advance COMMAND test_glyph_advance)
set_tests_properties(glyph_advance PROPERTIES LABELS unit TIMEOUT 10)

# The bounds of the engine helpers: the real units, with the sections a test does not call dropped from the link.
set(engine "${game}/ENGINE")
set(engine_bounds_units
    "${engine}/ANIMPOOL/ANIMPOOL_READSIGNEDBITS.c"
    "${engine}/CONTPAD/CONTPAD.c"
    "${engine}/CONTROL/CONTROL.c"
    "${engine}/CONTROL/CONTROL_CYCLEACTORSNAPSHOTMODE.c"
    "${engine}/DEFS/DEFS.c"
    "${engine}/DEFS/DEFS_IMAGE.c"
    "${engine}/GHOT.c"
    "${engine}/LINK/LINK.c"
    "${engine}/LISTS/LISTS.c")
set_source_files_properties(${engine_bounds_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include;${PROJECT_SOURCE_DIR}/code/game"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_engine_unit_bounds test_engine_bounds.c ${engine_bounds_units})
target_compile_features(test_engine_unit_bounds PRIVATE c_std_23)
target_include_directories(test_engine_unit_bounds PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_engine_unit_bounds PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_engine_unit_bounds PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_engine_unit_bounds PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_engine_unit_bounds PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_engine_unit_bounds PRIVATE -Wl,--gc-sections)
target_link_libraries(test_engine_unit_bounds PRIVATE motech_core motech_render m)
add_test(NAME engine_unit_bounds COMMAND test_engine_unit_bounds)
set_tests_properties(engine_unit_bounds PROPERTIES LABELS unit TIMEOUT 10)
