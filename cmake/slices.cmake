# SPDX-License-Identifier: GPL-3.0-or-later
# Canonical MoTech-backed C23 targets for MonkeyWars 1.1.
# Each Wave 1 slice populates its own target sources while linking the shared MoTech core.

set(RAGE_MOTECH_CORE_LIBS
    motech_core
    motech_pack
    motech_ui
    motech_render
    motech_audio
    motech_input
    motech_look
    motech_pointer
    motech_cursor
    motech_touch
    motech_seat
    motech_prompt
    motech_interp
    motech_viewport
    motech_net
    motech_participant
    motech_sim
    motech_rollback
    motech_session
    motech_nav
)

function(rage_configure_slice_target target_name)
    target_compile_features(${target_name} PUBLIC c_std_23)
    target_include_directories(${target_name} PUBLIC
        "${CMAKE_SOURCE_DIR}/code"
    )
    target_link_libraries(${target_name} PUBLIC ${RAGE_MOTECH_CORE_LIBS})
endfunction()

# rage_slice_library(<name> GLOB <pattern>... [EXCLUDE <regex>...] [RECURSE] [PLAIN] [LINK <lib>...])
# One static C23 library per slice. GLOB patterns are relative to the source root and name the units the slice owns,
# so a slice adds or deletes a unit by touching only its own directory. An empty match is a configure error: a slice
# that lost every unit is a plan defect, never a silent empty library. EXCLUDE regexes match the path relative to the
# source root. PLAIN keeps the strict warning set off (the game units).
function(rage_slice_library name)
    cmake_parse_arguments(PARSE_ARGV 1 slice "RECURSE;PLAIN" "" "GLOB;EXCLUDE;LINK")
    if(NOT slice_GLOB)
        message(FATAL_ERROR "rage_slice_library(${name}) needs GLOB patterns")
    endif()
    set(patterns)
    foreach(pattern IN LISTS slice_GLOB)
        list(APPEND patterns "${PROJECT_SOURCE_DIR}/${pattern}")
    endforeach()
    if(slice_RECURSE)
        file(GLOB_RECURSE sources CONFIGURE_DEPENDS ${patterns})
    else()
        file(GLOB sources CONFIGURE_DEPENDS ${patterns})
    endif()
    foreach(regex IN LISTS slice_EXCLUDE)
        list(FILTER sources EXCLUDE REGEX "${regex}")
    endforeach()
    list(SORT sources)
    if(NOT sources)
        message(FATAL_ERROR "rage_slice_library(${name}): no source matches ${slice_GLOB}")
    endif()
    add_library(${name} STATIC ${sources})
    rage_configure_slice_target(${name})
    if(slice_LINK)
        target_link_libraries(${name} PUBLIC ${slice_LINK})
    endif()
    if(NOT slice_PLAIN)
        rw_warnings(${name})
    endif()
endfunction()

# The units every build names. Each slice owns the directories its patterns point at:
#   rw_sys       code/sys, code/qcommon without the pack files, code/debug
#   rw_assets    code/assets and the pack files of code/qcommon
#   rw_renderer  code/renderer and the video units of code/sys
#   rw_ui        code/ui
#   rw_input     code/input, code/client (the scenario runner included) and code/sys/sys_input.c
#   rw_audio     code/audio and code/sys/sys_audio.c
#   rw_game      code/game/src, the cartridge game as plain sources
#   rw_level     code/level, the builders and the draw of pack arenas
#   rw_fighter   code/fighter, the pose and the ragdoll of pack characters
#   rw_trials    code/trials, the maps of the Trials and the run through one
function(rage_define_slices sdl_target)
    set(qcommon_assets "code/qcommon/(pack_mods|com_fs|com_file|com_json)")
    rage_slice_library(rw_sys
        GLOB code/sys/*.c code/qcommon/*.c code/debug/*.c
        EXCLUDE "code/sys/sys_(video|gpu|input|audio)[^/]*$" "code/sys/sys_(game_entry|profiler)\\.c$" "${qcommon_assets}"
        LINK ${sdl_target} shimmy motech_netudp Threads::Threads)
    rage_slice_library(rw_assets
        GLOB code/assets/*.c code/qcommon/pack_mods*.c code/qcommon/com_fs*.c code/qcommon/com_file.c
            code/qcommon/com_json*.c
        EXCLUDE "code/assets/pack_pk3\\.c$"
        LINK rage_sha256 rage_pk3 ${sdl_target})
    # One sys_video.c body over one Sys_GpuDevice backend per platform (sys_gpu_sdl.c desktop, sys_gpu_gles3.c Android).
    if(ANDROID)
        set(gpu_backend code/sys/sys_gpu_gles3.c)
    else()
        set(gpu_backend code/sys/sys_gpu_sdl.c)
    endif()
    rage_slice_library(rw_renderer
        GLOB code/renderer/*.c code/sys/sys_video*.c ${gpu_backend}
        LINK ${sdl_target} shimmy Threads::Threads)
    rage_slice_library(rw_ui GLOB code/ui/*.c code/ui/screens/*.c)
    rage_slice_library(rw_input
        GLOB code/input/*.c code/client/*.c code/sys/sys_input.c
        LINK ${sdl_target})
    rage_slice_library(rw_audio
        GLOB code/audio/*.c code/sys/sys_audio.c
        LINK ${sdl_target} Threads::Threads)
    rage_slice_library(rw_game
        GLOB code/game/src/*.c code/game/*.c
        EXCLUDE "code/game/src/.*/(tests|TESTS)/"
        RECURSE PLAIN)
    rage_slice_library(rw_level GLOB code/level/*.c)
    rage_slice_library(rw_fighter GLOB code/fighter/*.c LINK motech_animation motech_physics)
    rage_slice_library(rw_trials GLOB code/trials/*.c)
    target_include_directories(rw_renderer PRIVATE "${CMAKE_BINARY_DIR}/generated")
    if(NOT ANDROID)
        # The Vulkan headers SDL carries: the GPU device reads the size limit SDL_GPU does not report.
        target_include_directories(rw_renderer SYSTEM PRIVATE "${sdl3_SOURCE_DIR}/src/video/khronos")
    endif()
    add_dependencies(rw_renderer rage_shaders)
    target_include_directories(rw_sys PRIVATE "${CMAKE_BINARY_DIR}/generated")
    add_dependencies(rw_sys rage_shaders)
    # The overlay table that cmake/overlays.cmake wrote.
    target_include_directories(rw_assets PRIVATE "${CMAKE_BINARY_DIR}/generated")
    # The units of one slice call the other slices, so the group is scanned until nothing stays undefined.
    add_library(rw_engine INTERFACE)
    target_link_libraries(rw_engine INTERFACE
        "$<LINK_GROUP:RESCAN,rw_game,rw_sys,rw_assets,rw_renderer,rw_ui,rw_input,rw_audio,rw_level,rw_fighter,rw_trials>")
    # The plugins that the start of the game creates for pack characters.
    target_link_libraries(rw_engine INTERFACE motech_animation motech_ozz motech_jolt)
    if(UNIX)
        target_link_libraries(rw_engine INTERFACE m)
    endif()
endfunction()
