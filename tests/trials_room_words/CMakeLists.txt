# SPDX-License-Identifier: GPL-3.0-or-later
# The words of a room of a Trials run, under the map and over its flythrough, over the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_trials_room_words test_trials_room_words.c)
rw_warnings(test_trials_room_words)
target_include_directories(test_trials_room_words PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_trials_room_words PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_trials_room_words PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_trials_room_words PRIVATE rw_engine)
# The test stands in for the pack arenas, the models and the screen registry.
target_link_options(test_trials_room_words PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME trials_room_words COMMAND test_trials_room_words)
set_tests_properties(trials_room_words PROPERTIES LABELS unit TIMEOUT 10)
