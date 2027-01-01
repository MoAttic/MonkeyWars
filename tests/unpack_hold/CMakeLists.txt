# SPDX-License-Identifier: GPL-3.0-or-later
# The hold after a start that extracted a ROM: the completed screen holds until a press, sounds its whoosh and sweeps to
# black, and a start that extracted nothing goes to the boot sequence at once. The real hold, screen and sweep run, only
# the draw and the cover screen are faked.
if(NOT TARGET motech_core)
    return()
endif()
add_executable(test_unpack_hold
    test_unpack_hold.c
    "${PROJECT_SOURCE_DIR}/code/ui/ui_unpack_hold.c"
    "${PROJECT_SOURCE_DIR}/code/ui/menu_transition.c"
    "${PROJECT_SOURCE_DIR}/code/input/in_runner.c")
target_compile_features(test_unpack_hold PRIVATE c_std_23)
target_include_directories(test_unpack_hold PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/ui")
target_link_libraries(test_unpack_hold PRIVATE motech_core motech_pack motech_ui motech_render motech_input
                      ${RAGE_SDL_TARGET} $<$<NOT:$<BOOL:${MSVC}>>:m>)
target_compile_options(test_unpack_hold PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME unpack_hold COMMAND test_unpack_hold)
add_test(NAME unpack_hold_runner COMMAND test_unpack_hold runner)
set_tests_properties(unpack_hold unpack_hold_runner PROPERTIES LABELS unit TIMEOUT 10)
