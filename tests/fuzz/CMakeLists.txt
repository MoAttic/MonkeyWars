# SPDX-License-Identifier: GPL-3.0-or-later
# The fuzz programs of the game, thin adapters on the fuzz contract of MoTech (cmake/MoTechFuzz.cmake there). Each defines
# one parser or one driver of its tests/harness/fuzz.h. The flags, the runs and the cold-spot report are MoTech's. Only a tree
# configured with MOTECH_FUZZ has them.
if(NOT MOTECH_FUZZ)
    return()
endif()

# Every library of the game takes the sanitizers and the counters, as every library of MoTech does.
motech_fuzz_instrument(rw_sys rw_assets rw_renderer rw_ui rw_input rw_audio rw_game rw_level rw_fighter rw_trials rw_modes
    rw_net rage_install rage_pk3 rage_sha256)

# rage_fuzz(<name> COVERS <library>... MOST_BYTES <count> [SOURCES <file>...]): the program fuzz_<name>.c with the seeds of
# seeds/<name>.
function(rage_fuzz name)
    cmake_parse_arguments(PARSE_ARGV 1 FUZZ "" "MOST_BYTES" "COVERS;SOURCES")
    motech_fuzz_target(fuzz_${name} SOURCES fuzz_${name}.c ${FUZZ_SOURCES} COVERS ${FUZZ_COVERS}
        SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/seeds/${name}" MOST_BYTES ${FUZZ_MOST_BYTES})
    rw_warnings(fuzz_${name})
    target_include_directories(fuzz_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}")
endfunction()

# rage_fuzz_game(<name> ...): a program that plays the real game library with no window and no cartridge, as
# tests/runner_flows does. headless_game.c stands in for what a loaded arena gives.
function(rage_fuzz_game name)
    rage_fuzz(${name} SOURCES headless_game.c ${ARGN})
    target_compile_definitions(fuzz_${name} PRIVATE ${RAGE_GAME_DEFINITIONS})
    # The game headers are older C than the program's own units.
    target_compile_options(fuzz_${name} PRIVATE -w -Werror=incompatible-pointer-types
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_options(fuzz_${name} PRIVATE -Wl,--allow-multiple-definition)
    target_link_libraries(fuzz_${name} PRIVATE rw_engine)
endfunction()

rage_fuzz(documents COVERS rw_assets rw_trials MOST_BYTES 8192)
rage_fuzz(models COVERS rw_assets MOST_BYTES 8192)
rage_fuzz(pk3 COVERS rage_pk3 MOST_BYTES 4096)
rage_fuzz(saves COVERS rw_trials rw_input MOST_BYTES 4096)
rage_fuzz(console COVERS rw_sys MOST_BYTES 1024)
rage_fuzz(cartridge COVERS rage_install MOST_BYTES 8192)
foreach(program documents models saves console)
    target_link_libraries(fuzz_${program} PRIVATE rw_engine)
endforeach()
rage_fuzz_game(match COVERS rw_game rw_modes MOST_BYTES 4096)
rage_fuzz_game(menus COVERS rw_game rw_ui MOST_BYTES 4096)
