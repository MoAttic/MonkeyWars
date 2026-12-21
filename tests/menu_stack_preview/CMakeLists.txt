# SPDX-License-Identifier: GPL-3.0-or-later
# A screen under an overlay draws no 3D preview over it: the real range dispatch and the real Trials catalogue preview
# draw run, and only what surrounds them is faked.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR RAGE_N64COMPAT_M32)
    return()
endif()
set(game_units
    UI/SMOS/SM_SMNGR/SM_SMNGR.c
    FRONTEND/RESULTS/RESULTS_RENDERRESULTSOPTIONSPREVIEW.c)
list(TRANSFORM game_units PREPEND "${PROJECT_BINARY_DIR}/decomp/src/")
list(TRANSFORM game_units APPEND ".o")
set_source_files_properties(${game_units} PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE)
add_executable(test_menu_stack_preview test_menu_stack_preview.c ${game_units})
target_include_directories(test_menu_stack_preview PRIVATE "${PROJECT_SOURCE_DIR}/shim" "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/shim/boot")
target_compile_options(test_menu_stack_preview PRIVATE -Wall -Wextra -Werror -UNDEBUG -ffunction-sections -fdata-sections
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_options(test_menu_stack_preview PRIVATE "LINKER:--gc-sections")
add_test(NAME menu_stack_preview COMMAND test_menu_stack_preview)
set_tests_properties(menu_stack_preview PROPERTIES LABELS unit)
