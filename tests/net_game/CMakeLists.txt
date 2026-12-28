# SPDX-License-Identifier: GPL-3.0-or-later
# The network match of the full game between two processes over UDP. The real binding runs over the real player pool. The
# test stands in for the frontend that loads an arena, for the floor and for the walk.
if(NOT TARGET rw_engine OR NOT UNIX OR ANDROID)
    return()
endif()
add_executable(test_net_game test_net_game.c)
rw_warnings(test_net_game)
target_include_directories(test_net_game PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_net_game PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C _GNU_SOURCE)
# The game headers are older C than the test's own unit.
target_compile_options(test_net_game PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_net_game PRIVATE rw_engine)
target_link_options(test_net_game PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME net_game COMMAND test_net_game)
set_tests_properties(net_game PROPERTIES LABELS slice TIMEOUT 40)
