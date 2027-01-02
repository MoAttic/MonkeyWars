# SPDX-License-Identifier: GPL-3.0-or-later
# Every line of game text stays inside its own view of a split screen of up to 16 players. The real HUD layer, text draw
# and font layout run, and the renderer records where each line lands.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(fit_units "${game}/ONSCRN/HUD_DRAW.c" "${game}/ONSCRN/ONSCREEN_DRAWSCALEDMASKEDIMAGE.c"
    "${game}/ONSCRN/ONSCREEN_DRAWTEXTGLYPHS.c")
set_source_files_properties(${fit_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_split_text_fit test_split_text_fit.c ${fit_units} "${PROJECT_SOURCE_DIR}/code/renderer/r_font.c"
    "${PROJECT_SOURCE_DIR}/code/renderer/r_glyph.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_split.c" "${PROJECT_SOURCE_DIR}/code/qcommon/com_seat.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_surface.c")
target_compile_features(test_split_text_fit PRIVATE c_std_23)
target_include_directories(test_split_text_fit PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_split_text_fit PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_split_text_fit PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_split_text_fit PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_split_text_fit PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_split_text_fit PRIVATE -Wl,--gc-sections)
target_link_libraries(test_split_text_fit PRIVATE motech_viewport motech_glyph_cache motech_core motech_interp motech_render m)
add_test(NAME split_text_fit COMMAND test_split_text_fit)
set_tests_properties(split_text_fit PROPERTIES LABELS unit TIMEOUT 180)
