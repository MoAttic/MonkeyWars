# SPDX-License-Identifier: GPL-3.0-or-later
# What a tick of the players costs over a made level, with the real move, camera and aim sweeps. No test runs it. The seams of the
# soak arena are GNU linker wraps.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT TARGET rw_engine)
    return()
endif()

include("${PROJECT_SOURCE_DIR}/tests/soak_arena.cmake")
add_executable(bench_player_step bench_player_step.c)
rage_soak_arena(bench_player_step REAL Player_UpdatePlayerCamera Unicol_MoveActorWithCollision InstHdr_GetActorMotionState
    Gobjinst_GetActorHeight)
target_link_options(bench_player_step PRIVATE "LINKER:--wrap=Sys_RenderTargetSize")
target_link_libraries(bench_player_step PRIVATE m)
