# SPDX-License-Identifier: GPL-3.0-or-later
# What the death and the stun of a player show in its own view, for a person and for a watched bot, over the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_watched_view test_watched_view.c)
rw_warnings(test_watched_view)
target_include_directories(test_watched_view PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_watched_view PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_watched_view PRIVATE -w -Werror=incompatible-pointer-types
    -Werror=implicit-function-declaration -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_watched_view PRIVATE rw_engine)
# The test hears the dialogs, the messages and the draws, so its own calls win over the game's.
target_link_options(test_watched_view PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME watched_view COMMAND test_watched_view)
set_tests_properties(watched_view PROPERTIES LABELS unit TIMEOUT 10)
