# SPDX-License-Identifier: GPL-3.0-or-later
# The intro of a new climb of The Netherscape in the real game library: when it shows, what it sounds and where a press leads.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_netherscape_intro test_netherscape_intro.c)
rw_warnings(test_netherscape_intro)
target_include_directories(test_netherscape_intro PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_netherscape_intro PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_netherscape_intro PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_netherscape_intro PRIVATE rw_engine)
# The test fakes the data of the game, so its own calls win over the game's.
target_link_options(test_netherscape_intro PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME netherscape_intro COMMAND test_netherscape_intro)
set_tests_properties(netherscape_intro PROPERTIES LABELS unit TIMEOUT 10)
