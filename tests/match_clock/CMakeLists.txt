# SPDX-License-Identifier: GPL-3.0-or-later
# The clock of a timed match: the real clock and icon units with the constants the game ships, on recording draws.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(clock_units "${game}/AI/PLAYERAI/PLAYER_UPDATEFRAGTAGSELECTION.c" "${game}/AI/PLAYER/PLAYERAI_FINDTRANSIENTPLAYER.c"
    "${game}/AI/PLAYER/PLAYER_UPDATEFRAGTAGSELECTION_DATA.c" "${game}/DATA/NATIVE/game_values.c"
    "${game}/DATA/NATIVE/gameplay_constants.c")
set_source_files_properties(${clock_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_match_clock test_match_clock.c "${PROJECT_SOURCE_DIR}/tests/fighter_body/fallen_fake.c" ${clock_units}
    "${PROJECT_SOURCE_DIR}/tests/plain_match/no_boss.c" "${PROJECT_SOURCE_DIR}/code/qcommon/com_split.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_seat.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_surface.c")
target_include_directories(test_match_clock PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_match_clock PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_match_clock PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_match_clock PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_match_clock PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_match_clock PRIVATE -Wl,--gc-sections)
target_link_libraries(test_match_clock PRIVATE motech_viewport motech_core motech_render rw_modes m)
add_test(NAME match_clock COMMAND test_match_clock)
set_tests_properties(match_clock PROPERTIES LABELS unit TIMEOUT 10)
