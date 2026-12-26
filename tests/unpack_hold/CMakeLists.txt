# SPDX-License-Identifier: GPL-3.0-or-later
# The hold after a start that unpacked a ROM: a cold start holds the full bar until a press and then runs the whoosh sweep,
# a warm start goes to the boot sequence at once. The real hold and the real whoosh state machine run, and only the screen
# registry, the held bar and the cue are faked.
if(NOT TARGET motech_core)
    return()
endif()
add_executable(test_unpack_hold
    test_unpack_hold.c
    "${PROJECT_SOURCE_DIR}/code/ui/ui_unpack_hold.c"
    "${PROJECT_SOURCE_DIR}/code/ui/menu_motion.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/title_whoosh.c")
target_compile_features(test_unpack_hold PRIVATE c_std_23)
target_include_directories(test_unpack_hold PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/ui")
target_link_libraries(test_unpack_hold PRIVATE motech_core motech_pack motech_ui motech_render
                      $<$<NOT:$<BOOL:${MSVC}>>:m>)
target_compile_options(test_unpack_hold PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME unpack_hold COMMAND test_unpack_hold)
set_tests_properties(unpack_hold PROPERTIES LABELS unit TIMEOUT 10)
