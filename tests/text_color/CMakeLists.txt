# SPDX-License-Identifier: GPL-3.0-or-later
# The colour of a line of game text: the real glyph draw with the HUD call recorded.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(text_color_units "${game}/ONSCRN/ONSCREEN_DRAWTEXTGLYPHS.c")
set_source_files_properties(${text_color_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_text_color test_text_color.c ${text_color_units})
target_compile_features(test_text_color PRIVATE c_std_23)
target_include_directories(test_text_color PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_text_color PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_text_color PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_text_color PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_text_color PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_text_color PRIVATE -Wl,--gc-sections)
target_link_libraries(test_text_color PRIVATE motech_core motech_render m)
add_test(NAME text_color COMMAND test_text_color)
set_tests_properties(text_color PROPERTIES LABELS unit TIMEOUT 10)
