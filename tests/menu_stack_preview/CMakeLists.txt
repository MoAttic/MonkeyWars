# SPDX-License-Identifier: GPL-3.0-or-later
# A screen under an overlay draws no 3D preview over it: the real range dispatch and the real Trials catalogue preview
# draw run, and only what surrounds them is faked.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    return()
endif()
set(game_units
    "${PROJECT_SOURCE_DIR}/code/game/src/UI/SMOS/SM_SMNGR/SM_SMNGR.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/RESULTS/RESULTS_RENDERRESULTSOPTIONSPREVIEW.c")
set_source_files_properties(${game_units} PROPERTIES COMPILE_OPTIONS "-w")
add_executable(test_menu_stack_preview test_menu_stack_preview.c ${game_units})
target_include_directories(test_menu_stack_preview PRIVATE "${PROJECT_SOURCE_DIR}/code")
target_compile_definitions(test_menu_stack_preview PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(test_menu_stack_preview PRIVATE -Wall -Wextra -Werror -UNDEBUG -ffunction-sections -fdata-sections
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_options(test_menu_stack_preview PRIVATE "LINKER:--gc-sections")
add_test(NAME menu_stack_preview COMMAND test_menu_stack_preview)
set_tests_properties(menu_stack_preview PROPERTIES LABELS unit)
