# SPDX-License-Identifier: GPL-3.0-or-later
# Camera, cinema, screen effect and particle units run twice over poisoned memory and must give the same digests.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(units
    "${game}/AI/WEAPONSHAKE/WEAPONSHAKE.c"
    "${game}/CAMERA/CAMERA/CAMERA.c"
    "${game}/CAMERA/CAMERA/CAMERA_LENS.c"
    "${game}/CAMERA/GSKY/GSKY_RESETFADESTATE.c"
    "${game}/CAMERA/GSKY/GSKY_STARTFADE.c"
    "${game}/CAMERA/GSKY/GSKY_STARTFADEMODEONE.c"
    "${game}/CAMERA/GSKY/GSKY_STARTFADEMODETWO.c"
    "${game}/CAMERA/GSKY/GSKY_GETOBJECTPOSITIONAT260.c"
    "${game}/CAMERA/GSKY/SKY_POSTTARGETEDSCREENMESSAGE.c"
    "${game}/CAMERA/SKY/SKY.c"
    "${game}/ENGINE/CACHE/LIST/LIST.c"
    "${game}/ENGINE/CINEMA/CINEMA/CINEMA.c"
    "${game}/ENGINE/CONTROL/CONTROL_CYCLEACTORSNAPSHOTMODE.c"
    "${game}/ENGINE/DEFS/DEFS.c"
    "${game}/ENGINE/GAMEFLOW/UPDATEFADETRANSITION.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_BUILDLOOKATMATRIX.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_GETANGLEDISTANCE.c"
    "${game}/ENGINE/GRAPHU64/GRAPHU64_MATRIXFROMEULERXYZ.c"
    "${game}/ENGINE/PARTICLE/PARTICLE_UPDATESINEMOTION.c"
    "${game}/ENGINE/PARTICLE/PARTICLE_UPDATESYSTEM.c"
    "${game}/ENGINE/RUMBLE/RUMBLE.c"
    "${game}/ENGINE/UNICOL/UNICOL/CCINEMA_DRAWMESSAGES.c"
    "${game}/MENU/TRACK/TRACK.c"
    "${game}/MENU/TRACK/TRACK_DRAWLETTERBOXBORDER.c"
    "${game}/MENU/TRACK/TRACK_GETTRACKTARGETPOSITION.c"
    "${game}/MENU/TRACK/TRACK_LOADTRACKSEQUENCE.c"
    "${game}/MENU/TRACK/TRACK_UPDATETRACKCAMERA.c")
set_source_files_properties(${units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")

set(target test_game_cinema_camera_and_effects_determinism)
# The test's own objects come first, so its seams win over the cartridge copies the units reach.
add_executable(${target} main.c scene_camera.c scene_cinema.c scene_effects.c scene_particles.c stubs.c ${units})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2)
# The game headers are older C than the test's own sources.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -Werror=implicit-function-declaration
    -UNDEBUG -fno-strict-aliasing -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine motech_pack m)
target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition -Wl,--gc-sections)
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()

foreach(scene camera cinema messages effects particles)
    set(name game_scene_determinism_${scene})
    add_test(NAME ${name} COMMAND ${target} ${scene})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 30)
endforeach()
