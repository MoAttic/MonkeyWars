# SPDX-License-Identifier: GPL-3.0-or-later
# The weapon a climb of The Netherscape draws, from the map over the notice into the hands of the player, in the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_netherscape_weapon test_netherscape_weapon.c)
rw_warnings(test_netherscape_weapon)
target_include_directories(test_netherscape_weapon PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_netherscape_weapon PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_netherscape_weapon PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_netherscape_weapon PRIVATE rw_engine)
# The test keeps the characters of the world, so its own call wins over the game's.
target_link_options(test_netherscape_weapon PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME netherscape_weapon COMMAND test_netherscape_weapon)
set_tests_properties(netherscape_weapon PROPERTIES LABELS unit TIMEOUT 10)
