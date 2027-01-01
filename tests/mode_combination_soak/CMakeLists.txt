# SPDX-License-Identifier: GPL-3.0-or-later
# Matches of every mode, arena, seat count, team split, skill, weapon and frame rate one after the other over the real game library.
# What surrounds the players is wrapped at link time, and only GNU compatible ELF linkers can wrap a symbol.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT TARGET rw_engine)
    return()
endif()

include("${PROJECT_SOURCE_DIR}/tests/soak_arena.cmake")
set(target test_mode_combination_soak)
add_executable(${target} ${target}.c soak_match.c soak_starts.c)
rage_soak_arena(${target})
foreach(seam G_PauseStartQuickmatch G_PauseStartTrial G_PauseHoldBlack G_SequenceBegin G_MusicArena Achieve_CopyPreset
        Random_GetStageTransitionResource
        Particle_SpawnEffectGroup SpawnModelEffect CScene_StartEventClips)
    target_link_options(${target} PRIVATE "LINKER:--wrap=${seam}")
endforeach()
foreach(part RANGE 3)
    add_test(NAME mode_combination_soak_${part} COMMAND ${target} ${part})
    set_tests_properties(mode_combination_soak_${part} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
