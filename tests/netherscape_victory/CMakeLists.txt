# SPDX-License-Identifier: GPL-3.0-or-later
# The song after a boss of The Netherscape, the counts of its map and the links it breaks, in the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_netherscape_victory test_netherscape_victory.c)
rw_warnings(test_netherscape_victory)
target_include_directories(test_netherscape_victory PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_netherscape_victory PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_netherscape_victory PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_netherscape_victory PRIVATE rw_engine)
# The test records the songs the mixer gets and keeps the page of the results shut, so its own calls win over the game's.
target_link_options(test_netherscape_victory PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME netherscape_victory COMMAND test_netherscape_victory)
set_tests_properties(netherscape_victory PROPERTIES LABELS unit TIMEOUT 10)
