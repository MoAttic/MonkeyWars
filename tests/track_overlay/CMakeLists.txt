# SPDX-License-Identifier: GPL-3.0-or-later
# The colour of the track overlay. The real overlay runs over the real scale table of game_values.c.
# The functions and globals the test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(units "${game}/MENU/TRACK/TRACK_DRAWTRACKOVERLAY.c" "${game}/DATA/NATIVE/game_values.c")
set_source_files_properties(${units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_track_overlay test_track_overlay.c ${units})
target_include_directories(test_track_overlay PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_track_overlay PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_track_overlay PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
# The scene headers name the pack types of the engine.
target_link_libraries(test_track_overlay PRIVATE motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(test_track_overlay PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_track_overlay PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_track_overlay PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_track_overlay PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_track_overlay PRIVATE m)
endif()
add_test(NAME track_overlay COMMAND test_track_overlay)
set_tests_properties(track_overlay PROPERTIES LABELS unit TIMEOUT 10)
