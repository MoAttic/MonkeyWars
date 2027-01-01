# SPDX-License-Identifier: GPL-3.0-or-later
# The test layers after every add_test. A unit or install test takes at most 100 ms of CPU time, so the fast gate
# (ctest -L '^(unit|install)$') stays quick on every build. Tests that need longer leave it here for a layer:
#   slice: real runtime work, such as SDL or GPU frames, crashes, whole installs and long simulated sweeps
#   audit: scanners of the whole repository and the self tests of the build and CI scripts
# tools/ci/ci.sh runs both layers. A test keeps its other labels (crash, for one). A slice test that also carries the
# sanitize label still runs under the sanitizers of tools/ci/sanitize-gate.sh.
# tools/ci/unit_duration_gate.c says how the 100 ms is measured.
include_guard(GLOBAL)

# Every test build compiles with Clang: a unit test result from gcc is not a result of the shipped compiler. Windows MSVC and
# Android builds have their own toolchains and skip this check.
if(BUILD_TESTING AND NOT MSVC AND NOT ANDROID AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang$")
    message(FATAL_ERROR "The test layers need Clang, found ${CMAKE_C_COMPILER_ID} (${CMAKE_C_COMPILER}): put LLVM first on PATH")
endif()

# Every directory this configure processed, so a table row of a directory left out of this build is skipped.
function(rage_test_layer_dirs out dir)
    set(all "${dir}")
    get_property(subdirs DIRECTORY "${dir}" PROPERTY SUBDIRECTORIES)
    foreach(sub IN LISTS subdirs)
        rage_test_layer_dirs(found "${sub}")
        list(APPEND all ${found})
    endforeach()
    set(${out} "${all}" PARENT_SCOPE)
endfunction()
rage_test_layer_dirs(rage_test_layer_known "${CMAKE_SOURCE_DIR}")

# rage_test_layer(<layer> <source dir> <test>...): the tests of that directory trade their layer label for this one.
function(rage_test_layer layer dir)
    cmake_path(ABSOLUTE_PATH dir BASE_DIRECTORY "${CMAKE_SOURCE_DIR}" NORMALIZE)
    string(REGEX REPLACE "/$" "" dir "${dir}")
    if(NOT dir IN_LIST rage_test_layer_known)
        return()
    endif()
    get_property(present DIRECTORY "${dir}" PROPERTY TESTS)
    foreach(name IN LISTS ARGN)
        if(NOT name IN_LIST present)
            continue()
        endif()
        get_property(labels TEST "${name}" DIRECTORY "${dir}" PROPERTY LABELS)
        list(REMOVE_ITEM labels unit install slice audit)
        list(PREPEND labels ${layer})
        set_property(TEST "${name}" DIRECTORY "${dir}" PROPERTY LABELS "${labels}")
    endforeach()
endfunction()

# rage_test_layer_runs(<layer> <source dir> <test>...): the same for tests that are split, each with all its runs. The runs of
# <test> are named <test>_<run>, and so are the comparisons where it has more than one. A comparison brings its runs with it
# and is metered with them. A name with no run stops the configure, so a split or a new name cannot put the runs back into the fast gate.
function(rage_test_layer_runs layer dir)
    cmake_path(ABSOLUTE_PATH dir BASE_DIRECTORY "${CMAKE_SOURCE_DIR}" NORMALIZE OUTPUT_VARIABLE folder)
    if(NOT folder IN_LIST rage_test_layer_known)
        return()
    endif()
    get_property(present DIRECTORY "${folder}" PROPERTY TESTS)
    if(NOT present)
        return() # the folder makes no test on this platform
    endif()
    foreach(name IN LISTS ARGN)
        set(runs ${present})
        list(FILTER runs INCLUDE REGEX "^${name}_")
        if(NOT runs)
            message(FATAL_ERROR "test layers: ${dir} has no test ${name} with runs")
        endif()
        rage_test_layer("${layer}" "${dir}" ${name} ${runs})
    endforeach()
endfunction()

# A Windows cross build makes programs this host cannot run, so none of its tests run here: ctest lists each one as
# disabled. They run on Windows.
if(WIN32 AND NOT CMAKE_HOST_WIN32)
    foreach(dir IN LISTS rage_test_layer_known)
        get_property(tests DIRECTORY "${dir}" PROPERTY TESTS)
        foreach(name IN LISTS tests)
            set_property(TEST "${name}" DIRECTORY "${dir}" PROPERTY DISABLED TRUE)
        endforeach()
    endforeach()
endif()

rage_test_layer(slice .
    sys_test_pipeline_prewarm
    # Whole prepack screens rendered in software at up to 3840x2160.
    prepack)
rage_test_layer(slice code/sys/tests sys_test_jobs_stress)
# Every pair of hundreds of graph points.
rage_test_layer(slice code/level/tests level_test_level_nav_dense)
rage_test_layer(slice code/renderer/tests r_test_framequeue_stress r_test_plugin_smp)
# Hundreds of frames on a software GPU device.
rage_test_layer(slice tests/smp_parity smp_parity_vulkan smp_switch_vulkan smp_parity_gles smp_switch_gles
    smp_parity_gles2 smp_switch_gles2 smp_shown_vulkan smp_shown_gles)
rage_test_layer(slice tests/gles2_device device_pictures_desktop device_pictures_gles2 device_pictures_gles3
    device_pictures_same_gles2 device_pictures_same_gles3)
# Every line at every place in every view of 1 to 16, on three frames.
rage_test_layer(slice tests/split_text_fit split_text_fit)
# Three seconds of mouse motion stepped by the microsecond, twice for every rate of the matrix.
rage_test_layer(slice code/input/tests in_test_look_math)
rage_test_layer(slice tests/add_content add_content_host add_content_overlay add_content_matrix)
# Ten lives of an install, each with its setup, upgrade and uninstall.
rage_test_layer(slice tests/install install_matrix)
# The tests that read a real ROM (RAGE_INSTALL_ROM_DIR) are slice tests: a fast test mocks the ROM.
rage_test_layer(slice tests/install install_game2 install_module install_catalog_real)
rage_test_layer(slice packaging/native/tests pack_world pack_export_rom pack_multi_rom_real)
rage_test_layer(slice code/assets/tests assets_test_particle_sounds_rom
    assets_test_fighter_bodies_rom assets_test_floating_platforms_rom)
rage_test_layer(slice code/fighter/tests fighter_unit_gib_cast_rom)
rage_test_layer(slice code/audio/tests
    # Seconds of sound through the SDL disk and dummy devices, in device time.
    s_test_out s_test_out_hole_128 s_test_out_hole_441 s_test_out_hole_512 s_test_out_hole_1024 s_test_music
    # The options table reopens a real SDL dummy stream over and over, and each close waits out a device buffer.
    s_test_options)
# Hundreds of songs handed between the game thread and one that mixes.
rage_test_layer("slice;sanitize" code/audio/tests s_test_songs)
# The asset test loads the UI art from disk and composites tall rocks and huge pictures.
rage_test_layer(slice code/ui/tests ui_test_assets)
# Every render of every matrix rate through the renderer plugin.
rage_test_layer(slice tests/framerate framerate_cadence)
# Long sweeps of the mixer, the menus and the update prompt: thousands of steps each, over 100 ms even alone.
rage_test_layer(slice tests/audio_music_mixer_and_cues_stress audio_stress_mixer audio_stress_midi audio_stress_events)
rage_test_layer(slice tests/client_runner_capture_and_update_stress client_stress_update)
# A long and a short line at every place of every view, 1 to 16 players at three frame sizes: 5 s of CPU.
rage_test_layer("slice;sanitize" tests/split_text_fit split_text_fit)
# The kill counter drawn through the real HUD and font store, 101 ms of CPU on a GitHub runner.
rage_test_layer("slice;sanitize" tests/game_hud_radar_and_onscreen_determinism game_hud_determinism_counters)
rage_test_layer(slice tests/packaging_cues_midi_model_and_sprites_determinism packaging_codec_determinism_model_glb)
rage_test_layer(slice tests/sys_game_entry_and_startup_error_edges sys_edges_entry_cli)
rage_test_layer(slice tests/ui_navigation_focus_and_layout_exhaustive ui_nav_graph)
rage_test_layer(slice tests/ui_theme_widgets_and_screens_stress ui_stress_widgets ui_stress_screens)
# 40 weapons by the script and by the C hands, three runs each for people and for bots.
rage_test_layer("slice;sanitize" code/assets/tests assets_test_pack_moa_weapon)
# A sweep of the reach of every joint, and an arena walked through the real loop at four rates.
rage_test_layer("slice;sanitize" code/fighter/tests fighter_unit_doll_reach)
rage_test_layer("slice;sanitize" tests/motion_smoothness motion_smoothness)
# Attract matches of every mode with one to sixteen views, every seat taken.
rage_test_layer("slice;sanitize" tests/attract_soak attract_soak)
# Thousands of short matches, each start of a match among them.
rage_test_layer("slice;sanitize" tests/mode_combination_soak mode_combination_soak_0 mode_combination_soak_1
    mode_combination_soak_2 mode_combination_soak_3)
# Minutes of falls through the real physics, and a world full of bodies.
rage_test_layer("slice;sanitize" code/fighter/tests fighter_unit_fighter_doll fighter_unit_gib_ground fighter_unit_ragdoll_ceiling
    fighter_unit_ragdoll_wall
    fighter_unit_ragdoll_ground_flat_over_limp fighter_unit_ragdoll_ground_flat_over_driven
    fighter_unit_ragdoll_ground_flat_under_limp fighter_unit_ragdoll_ground_flat_under_driven
    fighter_unit_ragdoll_ground_slope_over_limp fighter_unit_ragdoll_ground_slope_over_driven
    fighter_unit_ragdoll_ground_slope_under_limp fighter_unit_ragdoll_ground_slope_under_driven)
rage_test_layer("slice;sanitize" tests/fighter_body fighter_fallen)
# Forked runs side by side, over 100 ms of CPU: quick only on idle cores.
rage_test_layer("slice;sanitize" tests/input_controllers_pak_and_keymap_determinism input_determinism_keymap
    input_determinism_pak input_determinism_touch input_determinism_seats)
# Whole program runs in forked or spawned processes, 90 ms of CPU and more on a busy runner.
rage_test_layer("slice;sanitize" tests/sys_game_entry_and_startup_error_edges sys_edges_entry_rom sys_edges_entry_packs
    sys_edges_entry_engine sys_edges_entry_task sys_edges_entry_steps sys_edges_entry_inbox sys_edges_entry_steady
    sys_edges_entry_mods sys_edges_entry_determinism)
rage_test_layer("slice;sanitize" tests/assets_models_levels_and_pack_io_determinism amlp_determinism_processes)
# Stress runs at 100 ms of CPU on a busy runner.
rage_test_layer("slice;sanitize" tests/ui_navigation_focus_and_layout_exhaustive ui_nav_stress_pack)
# The pages of a HUD, a menu and a pause at every rate, tick by tick, at each size.
rage_test_layer_runs("slice;sanitize" tests/ui_menus_options_and_hud_determinism ui_det_emission_20000x10984
    ui_det_emission_1337x777 ui_det_emission_419x1999 ui_det_emission_640x480)
# Comparisons of 8 to 40 runs, each a process of its own: over 100 ms of CPU together.
rage_test_layer_runs("slice;sanitize" tests/client_quickmatch_runner_and_capture_determinism client_determinism_runner
    client_determinism_quick_match client_determinism_display)
rage_test_layer_runs("slice;sanitize" tests/game_pause_title_and_demo_flow_determinism game_flow_determinism)
rage_test_layer_runs("slice;sanitize" tests/client_input_to_game_tick_pipeline_determinism input_tick_determinism_inputs
    input_tick_determinism_37hz input_tick_determinism_60hz input_tick_determinism_144hz input_tick_determinism_984hz)
# The cast page dealt over and over, matches of a pinned weapon, a look around while walking and a match with each drawn
# weapon: 97 to 136 ms of CPU on a busy runner.
rage_test_layer("slice;sanitize" code/ui/tests ui_test_create_cast)
rage_test_layer("slice;sanitize" tests/game_multi_match_and_trials_determinism game_modes_pinned)
rage_test_layer("slice;sanitize" tests/game_camera_split_aim_and_fov_determinism camera_view_walk_look)
rage_test_layer("slice;sanitize" tests/netherscape_weapon netherscape_weapon)
rage_test_layer_runs("slice;sanitize" tests/game_character_skins_models_and_bays_determinism
    character_determinism_bays-wide character_determinism_bays-small)
rage_test_layer_runs("slice;sanitize" tests/game_frontend_menus_saves_and_profiles_determinism
    frontend_options_determinism frontend_pak_determinism)
# Three runs each of the menus at every rate, of the steel and of all screens.
rage_test_layer_runs("slice;sanitize" tests/ui_console_keycaps_and_binding_determinism ui_determinism_rates
    ui_determinism_steel ui_determinism_screens)
# 6250 loadouts for each fighter of a match, so that the shares of all weapons can be judged.
rage_test_layer("slice;sanitize" code/client/tests client_test_quick_match)
# A quarter of a second of sound at 48 kHz, mixed at four tick rates in three block sizes.
rage_test_layer("slice;sanitize" tests/audio_midi_reverb_and_dsp_determinism audio_determinism_matrix_device)
# Every new key label copies the whole sheet of caps: 390 MB of fresh pages, over 100 ms of CPU where a page fault is dear.
rage_test_layer("slice;sanitize" code/ui/tests ui_test_steel_caps)
rage_test_layer("slice;sanitize" tests/ui_navigation_focus_and_layout_exhaustive ui_nav_stress_caps)
# 22 weapons tapped at every phase of a game frame: 594 runs of several simulated seconds.
rage_test_layer("slice;sanitize" tests/weapon_trigger weapon_trigger_every_weapon_30 weapon_trigger_every_weapon_60
    weapon_trigger_every_weapon_120 weapon_trigger_every_weapon_240)
# Every gun tapped at all phases of a frame, and 80 times at three lengths: up to 29 simulated seconds a gun.
rage_test_layer("slice;sanitize" tests/weapon_trigger weapon_trigger_tap_30 weapon_trigger_tap_60 weapon_trigger_tap_120
    weapon_trigger_tap_240 weapon_trigger_mash_30 weapon_trigger_mash_60 weapon_trigger_mash_120 weapon_trigger_mash_240)
# The menu screens drawn at every size of the matrix, their changes tick by tick.
rage_test_layer("slice;sanitize" code/ui/tests ui_test_scene)
rage_test_layer("slice;sanitize" tests/ui_console_overlay_and_text_layout_determinism uco_ui_overlay_determinism
    uco_ui_overlay_determinism_a5 uco_ui_overlay_determinism_5a)
# Every bit of the sound bank flipped, close to 100 ms of CPU alone.
rage_test_layer("slice;sanitize" tests/packaging_cues_midi_model_and_sprites_determinism
    packaging_codec_determinism_sound_bank_flips)
# The default font of the start drawn at four sizes up to 64 pixels, and one letter of each filtered at seven sizes.
rage_test_layer("slice;sanitize" code/sys/tests sys_test_boot_font)
# 47 seconds of songs, rendered to compare each turn of a loop and each seam sample for sample.
rage_test_layer("slice;sanitize" code/audio/tests s_test_loop)
# Six pages of 200 climbs, each checked room by room and link by link.
rage_test_layer("slice;sanitize" code/trials/tests trials_test_endless)
# Writes generated pk3 trees to disk: seconds of waiting under a busy disk.
rage_test_layer("slice;sanitize" tests/assets_pk3_mods_and_vfs_determinism assets_vfs_determinism_pk3)
# The section cache runs over faked level, job pool and fatal seams, so it belongs to the fast gate.
rage_test_layer(unit code/game/src/ENGINE/CACHE/tests test_cache_sections)

rage_test_layer(audit .
    bundle_check release_audit test_labels
    ci_release_workflow ci_native_module_lint
    # These compile C with Clang or scan the repository in a shell, around 100 ms on a busy host: audit work, not unit work.
    ci_playing_roms embed_dxil controller_pak_write_order
    # The MoTech guard reads every source file of the repository.
    motech_guard
    # Runs the scene rules over every tracked file under code/: a whole repository scanner.
    capture_scene_map)
