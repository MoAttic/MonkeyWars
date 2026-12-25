# SPDX-License-Identifier: GPL-3.0-or-later
# A grid with a huge column count and a line that negative letter spacing shrinks below nothing: the real layout and the
# real text measure.
if(NOT TARGET motech_core)
    return()
endif()
add_executable(test_mwui_grid_and_text_fixes
    test_mwui_grid_and_text_fixes.c
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_menu.c"
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_theme.c"
    "${PROJECT_SOURCE_DIR}/code/ui/ui_text.c")
rw_warnings(test_mwui_grid_and_text_fixes)
target_include_directories(test_mwui_grid_and_text_fixes PRIVATE "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/code/ui" "${PROJECT_SOURCE_DIR}/tests")
target_compile_options(test_mwui_grid_and_text_fixes PRIVATE -UNDEBUG)
if(RAGE_SANITIZERS)
    # A signed overflow must fail the test, not only print.
    target_compile_options(test_mwui_grid_and_text_fixes PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all
        -fno-omit-frame-pointer)
    target_link_options(test_mwui_grid_and_text_fixes PRIVATE -fsanitize=address,undefined)
endif()
target_link_libraries(test_mwui_grid_and_text_fixes PRIVATE motech_pointer motech_render motech_core m)
foreach(part grid text)
    add_test(NAME mwui_grid_and_text_fixes_${part} COMMAND test_mwui_grid_and_text_fixes ${part})
    set_tests_properties(mwui_grid_and_text_fixes_${part} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
