# SPDX-License-Identifier: GPL-3.0-or-later
# Canonical MoTech-backed C23 targets for MonkeyWars.
# Each slice library names its own sources and links the shared MoTech core.

set(RAGE_MOTECH_CORE_LIBS
    motech_core
    motech_pack
    motech_character
    motech_ui
    motech_installer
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
    motech_glyph_cache
    motech_net
    motech_participant
    motech_sim
    motech_rollback
    motech_session
    motech_nav
    motech_pause
    motech_frame_limit
)

function(rage_configure_slice_target target_name)
    target_compile_features(${target_name} PUBLIC c_std_23)
    target_include_directories(${target_name} PUBLIC
        "${CMAKE_SOURCE_DIR}/code"
    )
    target_link_libraries(${target_name} PUBLIC ${RAGE_MOTECH_CORE_LIBS})
endfunction()

# rage_slice_library(<name> GLOB <pattern>... [EXCLUDE <regex>...] [RECURSE] [GNU] [LINK <lib>...])
# One static C23 library per slice. GLOB patterns are relative to the source root and name the units the slice owns,
# so a slice adds or deletes a unit by touching only its own directory. An empty match is a configure error: a slice
# that lost every unit is a plan defect, never a silent empty library. EXCLUDE regexes match the path relative to the
# source root. Every slice takes the safety profile (cmake/safety.cmake). GNU keeps the GNU dialect of C, which the units
# of the game are written in.
function(rage_slice_library name)
    cmake_parse_arguments(PARSE_ARGV 1 slice "RECURSE;GNU" "" "GLOB;EXCLUDE;LINK")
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
    if(NOT slice_GNU)
        rw_warnings(${name})
    endif()
    rage_safety(${name})
    rage_profiler_time(${name})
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
#   rw_modes     code/modes, the game modes that play through the match of MoTech
#   rw_net       code/net, the network match behind the net commands
include("${CMAKE_CURRENT_LIST_DIR}/identity.cmake")
function(rage_define_slices sdl_target)
    set(qcommon_assets "code/qcommon/(pack_mods|com_fs|com_file|com_json)")
    rage_slice_library(rw_sys
        GLOB code/sys/*.c code/qcommon/*.c code/debug/*.c
        EXCLUDE "code/sys/sys_(video|gpu|input|audio)[^/]*$" "code/sys/sys_(game_entry|profiler)\\.c$" "${qcommon_assets}"
            "code/qcommon/com_note\\.c$"
        LINK rage_note ${sdl_target} shimmy shimmy_runtime motech_netudp Threads::Threads)
    rage_identity(rw_sys)
    # The session log and the crash capture use GNU calls (memfd_create, pipe2 and their like).
    set_source_files_properties(code/sys/sys_crash.c code/sys/sys_process.c PROPERTIES COMPILE_DEFINITIONS "_GNU_SOURCE=")
    rage_slice_library(rw_assets
        GLOB code/assets/*.c code/qcommon/pack_mods*.c code/qcommon/com_fs*.c code/qcommon/com_file.c
            code/qcommon/com_json*.c
        EXCLUDE "code/assets/pack_moa\\.c$"
        LINK rage_sha256 motech_pack ${sdl_target})
    # The port's own art, carried in the program so that it needs no pack that holds it (code/assets/builtin_art.h).
    set(builtin_dir "${PROJECT_BINARY_DIR}/builtin_art")
    file(MAKE_DIRECTORY "${builtin_dir}")
    set(builtin_sources "")
    set(builtin_art mark_model:models/mystic_qmark.glb mark_picture:textures/ui/mystic_qmark.png
        totem_picture:textures/ui/unexcavated_2_veiled_totem.png random_picture:textures/ui/random_mark.png
        flesh_picture:textures/gibs/flesh.png
        metal_picture:textures/gibs/metal.png ember_picture:textures/gibs/ember.png
        award_coin:models/award_coin.glb
        award_ragewars:data/awards/ragewars.json award_monkeywars:data/awards/monkeywars.json
        award_bronze:textures/awards/bronze.png award_steel:textures/awards/steel.png award_gold:textures/awards/gold.png
        award_dark:textures/awards/dark.png award_enamel:textures/awards/enamel.png award_blank:textures/awards/blank.png
        award_platinum:textures/awards/platinum.png award_packed_arena:textures/awards/packed_arena.png
        award_four_pads:textures/awards/four_pads.png
        award_world_tour:textures/awards/world_tour.png)
    foreach(weapon assault_rifle mag_60 minigun shotgun boomerang chest_burster emaciator flare_gun freeze_gun inflator
            plasma_rifle tek_crossbow grenades napalm_gel scorpion base-warhammer turok1-knife turok2-raptor_claw turok2-talon
            turok2-war_blade turok3-blade turok3-claw turok3-spear turok3-tomahawk)
        string(REPLACE "-" "_" weapon_symbol "${weapon}")
        list(APPEND builtin_art "weapon_${weapon_symbol}:textures/ui/weapons/${weapon}.png")
    endforeach()
    foreach(art ${builtin_art})
        string(REPLACE ":" ";" art_parts "${art}")
        list(GET art_parts 0 art_symbol)
        list(GET art_parts 1 art_file)
        set(art_input "${PROJECT_SOURCE_DIR}/code/assets/ui/${art_file}")
        set(art_c "${builtin_dir}/builtin_${art_symbol}.c")
        add_custom_command(OUTPUT "${art_c}"
            COMMAND "${RAGE_EMBED_BINARY}" --input "${art_input}" --output "${art_c}" --symbol builtin_${art_symbol}
            DEPENDS "${art_input}" "${RAGE_EMBED_BINARY}"
            COMMENT "Embedding the built in ${art_file}"
            VERBATIM)
        list(APPEND builtin_sources "${art_c}")
    endforeach()
    target_sources(rw_assets PRIVATE ${builtin_sources})
    if(RAGE_MOA)
        rage_moa_host(rw_assets)
    endif()
    # One sys_video.c body over the one Sys_GpuDevice that cmake/gpu.cmake chose.
    set(gpu_sdl code/sys/sys_gpu_sdl.c code/sys/sys_gpu_upload.c code/sys/sys_gpu_plan.c)
    set(gpu_gles3 code/sys/sys_gpu_gl.c code/sys/sys_gpu_gles3.c code/sys/sys_gpu_plan.c)
    set(gpu_gles2 code/sys/sys_gpu_gl.c code/sys/sys_gpu_gles2.c)
    set(gpu_soft code/sys/sys_gpu_soft.c code/sys/sys_gpu_plan.c code/soft/*.c)
    set(gpu_backend ${gpu_${RAGE_GPU}})
    set(gpu_shows motech_gpu motech_crt motech_oled_care)
    if(RAGE_GPU STREQUAL "sdl")
        list(APPEND gpu_shows motech_sdl3_gpu)
    elseif(RAGE_GPU MATCHES "^gles")
        list(APPEND gpu_shows rage_gl_passes)
    endif()
    rage_slice_library(rw_renderer
        GLOB code/renderer/*.c code/sys/sys_video*.c ${gpu_backend}
        LINK rage_note ${sdl_target} shimmy motech_decal motech_hold ${gpu_shows} Threads::Threads ${RAGE_GLESV2})
    rage_slice_library(rw_ui GLOB code/ui/*.c code/ui/screens/*.c LINK ${sdl_target})
    rage_slice_library(rw_input
        GLOB code/input/*.c code/client/*.c code/sys/sys_input.c
        LINK rage_note ${sdl_target} shimmy_runtime rw_ui)
    # The update check's socket calls need the POSIX declarations under strict C23.
    set_source_files_properties("${PROJECT_SOURCE_DIR}/code/client/cl_update_http.c"
        PROPERTIES COMPILE_DEFINITIONS _POSIX_C_SOURCE=200809L)
    rage_slice_library(rw_audio
        GLOB code/audio/*.c code/sys/sys_audio.c
        LINK ${sdl_target} Threads::Threads)
    rage_slice_library(rw_game
        GLOB code/game/src/*.c code/game/*.c
        EXCLUDE "code/game/src/.*/(tests|TESTS)/"
        LINK rage_note
        RECURSE GNU)
    rage_slice_library(rw_level GLOB code/level/*.c)
    rage_slice_library(rw_fighter GLOB code/fighter/*.c LINK motech_animation motech_physics motech_character_blend)
    rage_slice_library(rw_trials GLOB code/trials/*.c)
    rage_slice_library(rw_modes GLOB code/modes/*.c LINK rage_note motech_gamemode)
    rage_slice_library(rw_net GLOB code/net/*.c LINK motech_netudp)
    # The bridge reads the records of the game. -idirafter makes their older headers system headers.
    target_compile_options(rw_modes PRIVATE -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_compile_definitions(rw_modes PRIVATE ${RAGE_GAME_DEFINITIONS})
    target_include_directories(rw_renderer PRIVATE "${CMAKE_BINARY_DIR}/generated")
    if(RAGE_GPU STREQUAL "sdl")
        # The Vulkan headers SDL carries: the GPU device reads the size limit SDL_GPU does not report.
        target_include_directories(rw_renderer SYSTEM PRIVATE "${sdl3_SOURCE_DIR}/src/video/khronos")
    endif()
    add_dependencies(rw_renderer rage_shaders)
    # The install screen reads the dump table of the installer (packaging/native/inst.h), named from the project root.
    target_include_directories(rw_sys PRIVATE "${CMAKE_BINARY_DIR}/generated" "${PROJECT_SOURCE_DIR}")
    add_dependencies(rw_sys rage_shaders)
    # The overlay table that cmake/overlays.cmake wrote.
    target_include_directories(rw_assets PRIVATE "${CMAKE_BINARY_DIR}/generated")
    # The units of one slice call the other slices, so the group is scanned until nothing stays undefined.
    add_library(rw_engine INTERFACE)
    target_link_libraries(rw_engine INTERFACE
        "$<LINK_GROUP:RESCAN,rw_game,rw_sys,rw_assets,rw_renderer,rw_ui,rw_input,rw_audio,rw_level,rw_fighter,rw_trials,rw_modes,rw_net>")
    # The plugins that the start of the game creates for pack characters.
    target_link_libraries(rw_engine INTERFACE motech_animation motech_ozz motech_jolt)
    if(UNIX)
        target_link_libraries(rw_engine INTERFACE m)
    endif()
endfunction()
