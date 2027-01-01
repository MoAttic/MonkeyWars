# SPDX-License-Identifier: GPL-3.0-or-later
# The items to carry of The Netherscape, from a drop in the arena over the bag into a later match, in the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_netherscape_items test_netherscape_items.c)
rw_warnings(test_netherscape_items)
target_include_directories(test_netherscape_items PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_netherscape_items PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_netherscape_items PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_netherscape_items PRIVATE rw_engine)
# The test keeps the pool of the pickups and records the sounds and the lights, so its own calls win over the game's.
target_link_options(test_netherscape_items PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME netherscape_items COMMAND test_netherscape_items)
set_tests_properties(netherscape_items PROPERTIES LABELS unit TIMEOUT 10)
