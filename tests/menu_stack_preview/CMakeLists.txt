# SPDX-License-Identifier: GPL-3.0-or-later
# The title screens are plain trees: each one registers, solves in every window shape, holds no 3D viewport node that could
# draw a preview over a screen opened above it, and finds the words of every text row. The real trees, the real layout and
# the real screen check run, and only the registry is faked.
if(NOT TARGET motech_core)
    return()
endif()
add_executable(test_menu_stack_preview
    test_menu_stack_preview.c
    "${PROJECT_SOURCE_DIR}/code/ui/screens/action_pair.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/title_screens.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/cover_screens.c"
    "${PROJECT_SOURCE_DIR}/code/ui/menu_transition.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/title_prompt.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/rom_text.c"
    "${PROJECT_SOURCE_DIR}/code/ui/ui_screen_check.c"
    "${PROJECT_SOURCE_DIR}/code/ui/ui_screen_type.c"
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_menu.c"
    "${PROJECT_SOURCE_DIR}/code/ui/mwui_theme.c")
target_compile_features(test_menu_stack_preview PRIVATE c_std_23)
target_include_directories(test_menu_stack_preview PRIVATE "${PROJECT_SOURCE_DIR}/code")
target_link_libraries(test_menu_stack_preview PRIVATE motech_pointer motech_core motech_ui m)
target_compile_options(test_menu_stack_preview PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME menu_stack_preview COMMAND test_menu_stack_preview)
set_tests_properties(menu_stack_preview PROPERTIES LABELS unit TIMEOUT 10)
