# SPDX-License-Identifier: GPL-3.0-or-later
# The weapon a climb of The Catacombs draws, from the map over the notice into the hands of the player, in the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_catacombs_weapon test_catacombs_weapon.c)
rw_warnings(test_catacombs_weapon)
target_include_directories(test_catacombs_weapon PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_catacombs_weapon PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_catacombs_weapon PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_catacombs_weapon PRIVATE rw_engine)
# The test keeps the characters of the world, so its own call wins over the game's.
target_link_options(test_catacombs_weapon PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME catacombs_weapon COMMAND test_catacombs_weapon)
set_tests_properties(catacombs_weapon PROPERTIES LABELS unit TIMEOUT 10)
