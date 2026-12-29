# SPDX-License-Identifier: GPL-3.0-or-later
# No combat or explosion sound is heard on the Trials catalog screen: the real screen registry, the real pause and the real
# mixer. Only the data of the tree is faked, and the gameplay hold of the plugin is wrapped onto the test's mixer.
if(NOT TARGET rw_engine OR NOT UNIX OR APPLE)
    return()
endif()
add_executable(test_trials_menu_sfx test_trials_menu_sfx.c)
rw_warnings(test_trials_menu_sfx)
target_include_directories(test_trials_menu_sfx PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests"
    "${PROJECT_SOURCE_DIR}/code/audio/tests")
target_compile_definitions(test_trials_menu_sfx PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_trials_menu_sfx PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_trials_menu_sfx PRIVATE rw_engine m)
target_link_options(test_trials_menu_sfx PRIVATE -Wl,--allow-multiple-definition -Wl,--wrap=S_GameplayHold)
add_test(NAME trials_menu_sfx COMMAND test_trials_menu_sfx)
set_tests_properties(trials_menu_sfx PROPERTIES LABELS unit TIMEOUT 10)
