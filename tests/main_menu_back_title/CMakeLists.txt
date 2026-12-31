# SPDX-License-Identifier: GPL-3.0-or-later
# Main menu Back and Quit: both run the 13 frame whoosh sweep as a UI_Scene tree. Back enters the title fade when the sweep
# ends and Quit asks the frame loop to stop once the whoosh cue has ended. The real whoosh state machine and the real
# G_MenuTitleAction run, and only the screen registry, the audio events and the frame loop are faked.
if(NOT TARGET motech_core)
    return()
endif()
add_executable(test_main_menu_back_title
    test_main_menu_back_title.c
    "${PROJECT_SOURCE_DIR}/code/ui/menu_transition.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/support_state.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/title_prompt.c"
    "${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/MENU/TITLE/MENU_TITLEACTION.c")
target_compile_features(test_main_menu_back_title PRIVATE c_std_23)
target_include_directories(test_main_menu_back_title PRIVATE "${PROJECT_SOURCE_DIR}/code"
                           "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_main_menu_back_title PRIVATE motech_core $<$<NOT:$<BOOL:${MSVC}>>:m>)
target_compile_options(test_main_menu_back_title PRIVATE -Wall -Wextra -Werror -UNDEBUG)
if(RAGE_SANITIZERS)
    target_compile_options(test_main_menu_back_title PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_main_menu_back_title PRIVATE -fsanitize=address,undefined)
endif()
add_test(NAME main_menu_back_title COMMAND test_main_menu_back_title)
set_tests_properties(main_menu_back_title PROPERTIES LABELS unit TIMEOUT 10)
