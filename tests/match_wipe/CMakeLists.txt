# SPDX-License-Identifier: GPL-3.0-or-later
# The accept of the match start notice: the whoosh and the thirteen frame wipe run before the match starts, and the screen
# stays black until the session leaves the menu. The real notice and the real wipe run. The screen registry, the veil, the
# audio events and the match start are faked.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
add_executable(test_match_wipe test_match_wipe.c
    "${PROJECT_SOURCE_DIR}/code/game/src/MENU/OPTIONTRANSITION/OPTIONTRANSITION.c"
    "${PROJECT_SOURCE_DIR}/code/ui/menu_motion.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/title_whoosh.c")
target_compile_features(test_match_wipe PRIVATE c_std_23)
target_include_directories(test_match_wipe PRIVATE "${PROJECT_SOURCE_DIR}/code")
target_compile_definitions(test_match_wipe PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C)
target_compile_options(test_match_wipe PRIVATE -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_match_wipe PRIVATE motech_core m)
rw_warnings(test_match_wipe)
if(RAGE_SANITIZERS)
    target_compile_options(test_match_wipe PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_match_wipe PRIVATE -fsanitize=address,undefined)
endif()
add_test(NAME match_wipe COMMAND test_match_wipe)
set_tests_properties(match_wipe PROPERTIES LABELS unit TIMEOUT 10)
