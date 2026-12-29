# SPDX-License-Identifier: GPL-3.0-or-later
# The room of a model effect through the real spawn and pool update. The functions the test does not reach are dropped
# with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(effect_room_units "${game}/ENGINE/GAMEFLOW/GAMEFLOW.c" "${game}/ENGINE/INSTANCE/INSTHDR/INSTHDR.c"
    "${game}/ENGINE/INSTANCE/SIMPINST/BARREL_SPAWNACTOREFFECT_DATA.c"
    "${game}/ENGINE/INSTANCE/SIMPINST/SPINNING_ITEM.c" "${game}/AI/PLAYER/PLAYER_GETAMMOCAPACITY.c")
set_source_files_properties(${effect_room_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include")
add_executable(test_effect_room test_effect_room.c "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_pickups.c"
    ${effect_room_units}
    "${PROJECT_SOURCE_DIR}/tests/plain_match/no_boss.c")
target_include_directories(test_effect_room PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_effect_room PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_effect_room PRIVATE -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_effect_room PRIVATE motech_pack rw_modes)
if(RAGE_SANITIZERS)
    target_compile_options(test_effect_room PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_effect_room PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_effect_room PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_effect_room PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_effect_room PRIVATE m)
endif()
add_test(NAME effect_room COMMAND test_effect_room)
set_tests_properties(effect_room PROPERTIES LABELS unit TIMEOUT 10)
