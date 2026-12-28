# SPDX-License-Identifier: GPL-3.0-or-later
# Split screen network play over real UDP sockets. Each machine is a process of its own with the console of the game, and
# the test types the net commands into it. The fighters, their snapshots and their digest are those of the game, in a small
# world of the test. The lossy runs pass through a relay that drops datagrams.
if(NOT TARGET rw_engine OR NOT UNIX OR ANDROID)
    return()
endif()
add_executable(test_net_split_screen test_net_split_screen.c net_machine.c net_relay.c)
rw_warnings(test_net_split_screen)
target_include_directories(test_net_split_screen PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_net_split_screen PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C _GNU_SOURCE)
# The game headers are older C than the test's own unit.
target_compile_options(test_net_split_screen PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_net_split_screen PRIVATE rw_engine)
foreach(case commands seats_0 seats_10 passphrase)
    add_test(NAME net_split_screen_${case} COMMAND test_net_split_screen ${case})
    set_tests_properties(net_split_screen_${case} PROPERTIES LABELS slice TIMEOUT 90)
endforeach()
