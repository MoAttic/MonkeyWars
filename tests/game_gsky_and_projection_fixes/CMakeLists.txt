# SPDX-License-Identifier: GPL-3.0-or-later
# The camera projection, fade, shake and on screen text units, run at their edges. The real units run over stubbed
# neighbours. The functions the test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(gsky "${game}/CAMERA/GSKY")
set(gsky_units
    "${game}/CAMERA/ALLOCATESCENEEFFECT/ALLOCATESCENEEFFECT.c"
    "${gsky}/GSKY.c"
    "${gsky}/GSKY_CONTAINSVISIBLEPOINT.c"
    "${gsky}/GSKY_FINDSCREENMESSAGE.c"
    "${gsky}/GSKY_GETDISTANCETO.c"
    "${gsky}/GSKY_GETFLOORSURFACESHAKE.c"
    "${gsky}/GSKY_GETMASKEDEFFECTCOLOR.c"
    "${gsky}/GSKY_GETOBJECTPOSITIONAT260.c"
    "${gsky}/GSKY_LOADPROJECTIONMATRIX.c"
    "${gsky}/GSKY_PROJECTTOSCREEN.c"
    "${gsky}/GSKY_RESETFADESTATE.c"
    "${gsky}/GSKY_RESETHEADBOB.c"
    "${gsky}/GSKY_SETDAMAGEEFFECT.c"
    "${gsky}/GSKY_SETGAMEPLAYMODE.c"
    "${gsky}/GSKY_SETPLAYERVIEWINPUTS.c"
    "${gsky}/GSKY_STARTFADE.c"
    "${gsky}/GSKY_STARTFADEMODEONE.c"
    "${gsky}/GSKY_STARTFADEMODETWO.c"
    "${gsky}/SKY_STARTSCALEDSHAKE.c"
    "${game}/ONSCRN/ONSCREEN_DRAWSCALEDMASKEDIMAGE.c"
    "${game}/ENGINE/VISDATA/VISDATA.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_MATRIXFROMEULERXYZ.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_GETANGLEDISTANCE.c")
set_source_files_properties(${gsky_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_game_gsky_and_projection_fixes test_game_gsky_and_projection_fixes.c ${gsky_units})
target_include_directories(test_game_gsky_and_projection_fixes PRIVATE
    "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_game_gsky_and_projection_fixes PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_game_gsky_and_projection_fixes PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -fno-strict-aliasing -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
# The scene headers name the pack types of the engine.
target_link_libraries(test_game_gsky_and_projection_fixes PRIVATE motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(test_game_gsky_and_projection_fixes PRIVATE
        -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_game_gsky_and_projection_fixes PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_game_gsky_and_projection_fixes PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_game_gsky_and_projection_fixes PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_game_gsky_and_projection_fixes PRIVATE m)
endif()
add_test(NAME game_gsky_and_projection_fixes COMMAND test_game_gsky_and_projection_fixes)
set_tests_properties(game_gsky_and_projection_fixes PROPERTIES LABELS unit TIMEOUT 10)
