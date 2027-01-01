# SPDX-License-Identifier: GPL-3.0-or-later
# monkeywars_server, the game without a window: code/server gives the renderer, the UI, the input and the audio that the
# simulation calls, and none of them opens a device. It is a program of its own for a POSIX host.
#
# The slices of the simulation are linked as archives, by file. Their CMake targets carry the libraries of the windowed
# game, Shimmy's Wayland, X11 and font libraries and SDL, and a server must not need one of them. SDL is not linked at
# all: its call table names every SDL function, so one call to it brings the window, GPU and sound drivers in.
# The renderer, UI, input and audio slices are left out as a whole, so a call that code/server does not answer is a link
# error and never a silent pull of the windowed unit.
if(NOT UNIX OR APPLE OR ANDROID)
    return()
endif()

# The seams and the pieces of the program that a test drives alone.
set(RAGE_SERVER_SEAMS
    code/server/sv_bot_arms.c
    code/server/sv_bot_spread.c
    code/server/sv_bot_track.c
    code/server/sv_botwatch.c
    code/server/sv_console.c
    code/server/sv_content.c
    code/server/sv_loop.c
    code/server/sv_nav_file.c
    code/server/sv_navcheck.c
    code/server/sv_null_audio.c
    code/server/sv_null_client.c
    code/server/sv_null_input.c
    code/server/sv_null_menus.c
    code/server/sv_null_renderer.c
    code/server/sv_null_screens.c
    code/server/sv_platform.c
    code/server/sv_quit.c
    code/server/sv_results.c
    code/server/sv_thread.c)
# Units of the left out slices that the simulation reads and that touch no device: the match requests of the console, the
# Quickmatch draw, the check of pack cue tables, the words of the modes and
# of the cartridge, the count of humans and bots, the state of the drawer over the Trials map and the timed sweeps. A server that timed a sweep in another way would
# start a match on another tick than its clients.
set(RAGE_SERVER_SHARED
    code/audio/s_cues.c
    code/audio/s_pack_cues.c
    code/client/cl_quick_match.c
    code/client/cl_runner_match.c
    code/renderer/r_present.c
    code/ui/menu_transition.c
    code/ui/screens/headcount.c
    code/ui/screens/mode_words.c
    code/ui/screens/rom_text.c
    code/ui/screens/support_state.c
    code/ui/screens/title_prompt.c
    code/ui/screens/trial_drawer.c)
list(TRANSFORM RAGE_SERVER_SEAMS PREPEND "${PROJECT_SOURCE_DIR}/")
list(TRANSFORM RAGE_SERVER_SHARED PREPEND "${PROJECT_SOURCE_DIR}/")

# rage_server_options(<target>): the include paths and the warnings of a program that holds units of code/server.
function(rage_server_options target)
    target_link_libraries(${target} PRIVATE rage_options ${RAGE_MOTECH_CORE_LIBS})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}")
    # sys_crash.h names the types of Shimmy's crash reporter. Only its headers are used.
    target_include_directories(${target} SYSTEM PRIVATE "$<TARGET_PROPERTY:shimmy,INTERFACE_INCLUDE_DIRECTORIES>")
    rw_warnings(${target})
    # -idirafter makes the older headers of the game system headers.
    target_compile_options(${target} PRIVATE -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    # The server calls POSIX and Linux by their own names.
    target_compile_definitions(${target} PRIVATE ${RAGE_GAME_DEFINITIONS} _GNU_SOURCE)
endfunction()

add_executable(monkeywars_server "${PROJECT_SOURCE_DIR}/code/server/sv_main.c" ${RAGE_SERVER_SEAMS} ${RAGE_SERVER_SHARED})
rage_server_options(monkeywars_server)
rage_safety(monkeywars_server)
rage_release_lto(monkeywars_server)
set(server_archives "")
# Of shimmy it takes only the packer of the light images, which the import holds, and of moa_example_mods what the inbox asks.
foreach(archive rw_game rw_modes rw_level rw_fighter rw_trials rw_assets rw_sys rw_net rage_install rage_note rage_pk3 rage_sha256
        rage_mod_vorbis rage_build_version rage_light_none moa_example_mods shimmy)
    add_dependencies(monkeywars_server ${archive})
    list(APPEND server_archives "$<TARGET_FILE:${archive}>")
endforeach()
target_link_libraries(monkeywars_server PRIVATE -Wl,--start-group ${server_archives} -Wl,--end-group
    motech_animation motech_ozz motech_jolt motech_physics motech_character_blend motech_gamemode motech_netudp
    ${RAGE_MOTECH_CORE_LIBS} Threads::Threads m)
target_compile_options(monkeywars_server PRIVATE -ffunction-sections -fdata-sections)
target_link_options(monkeywars_server PRIVATE -no-pie -Wl,--gc-sections -static-libstdc++ -static-libgcc
    "LINKER:-Map,${CMAKE_CURRENT_BINARY_DIR}/monkeywars_server.map")
