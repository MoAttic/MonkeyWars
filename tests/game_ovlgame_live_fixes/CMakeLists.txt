# SPDX-License-Identifier: GPL-3.0-or-later
# Controller profile reset and the caches a scene release drops, run over the real overlay units.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(units
    "${game}/OVLGAME/CONTROLLER/CONTROLLER.c"
    "${game}/OVLGAME/SCENE/SCENE_UNPACKVISIBILITYGEOMETRY.c"
    "${PROJECT_SOURCE_DIR}/code/game/g_world.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_BUILDLOOKATMATRIX.c")
set_source_files_properties(${units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_game_ovlgame_live_fixes test_game_ovlgame_live_fixes.c ${units})
target_include_directories(test_game_ovlgame_live_fixes PRIVATE "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_game_ovlgame_live_fixes PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit. The units' other functions are dropped with their sections.
target_compile_options(test_game_ovlgame_live_fixes PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -fno-strict-aliasing -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_game_ovlgame_live_fixes PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_game_ovlgame_live_fixes PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_game_ovlgame_live_fixes PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_game_ovlgame_live_fixes PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_game_ovlgame_live_fixes PRIVATE m)
endif()
# The unit reads the level sections, whose headers come with the pack library.
target_link_libraries(test_game_ovlgame_live_fixes PRIVATE motech_pack)
foreach(part ports surface)
    add_test(NAME game_ovlgame_live_fixes_${part} COMMAND test_game_ovlgame_live_fixes ${part})
    set_tests_properties(game_ovlgame_live_fixes_${part} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
