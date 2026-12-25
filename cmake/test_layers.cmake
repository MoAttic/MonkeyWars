# SPDX-License-Identifier: GPL-3.0-or-later
# The test layers after every add_test. A unit or install test finishes within 100 ms, so the fast gate
# (ctest -L '^(unit|install)$') stays quick on every build. Tests that need longer leave it here for a layer:
#   slice: real runtime work, such as SDL or GPU frames, crashes, whole installs and long simulated sweeps
#   audit: scanners of the whole repository and the self tests of the build and CI scripts
# tools/ci/ci.sh runs both layers. A test keeps its other labels (crash, for one).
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

rage_test_layer(slice .
    sys_test_pipeline_prewarm sys_test_audio_exit settings_persistence install_x11_dialogs
    # Whole prepack screens rendered in software at up to 3840x2160.
    prepack)
rage_test_layer(slice code/common/tests com_test_crash_report com_test_sim_determinism_sweep
    com_test_inputlatch_sweep)
rage_test_layer(slice code/sys/tests sys_test_jobs_stress)
# Every pair of hundreds of graph points.
rage_test_layer(slice code/level/tests level_test_level_nav_dense)
rage_test_layer(slice code/renderer/tests r_test_framequeue_stress r_test_plugin_smp)
rage_test_layer(slice code/audio/tests s_test_thread_stress)
# Three seconds of mouse motion stepped by the microsecond, twice for every rate of the matrix.
rage_test_layer(slice code/input/tests in_test_look_math)
rage_test_layer(slice code/common/tests com_test_simloop_stress)
# The tests that read a real ROM (RAGE_INSTALL_ROM_DIR) are slice tests: a fast test mocks the ROM.
rage_test_layer(slice tests/install install_game install_game2 install_module install_world_pack install_media_pack
    install_import install_catalog_real install_rom_permutations_real install_layout install_packs_no_first_run)
rage_test_layer(slice packaging/native/tests pack_world pack_export_rom)
rage_test_layer(slice code/assets/tests assets_test_particle_sounds_rom assets_test_model_events_rom)
rage_test_layer(slice code/audio/tests s_test_audio_stall s_test_audio_clock_sweep
    # Seconds of sound through the SDL disk and dummy devices, in device time.
    s_test_out s_test_music
    # The options table reopens a real SDL dummy stream over and over, and each close waits out a device buffer.
    s_test_options)
# The asset test loads the UI art from disk and composites tall rocks and huge pictures.
rage_test_layer(slice code/ui/tests ui_test_assets)
# Every render of every matrix rate through the renderer plugin.
rage_test_layer(slice tests/framerate framerate_cadence)
# The section cache runs over faked level, job pool and fatal seams, so it belongs to the fast gate.
rage_test_layer(unit code/game/src/ENGINE/CACHE/tests test_cache_sections)

rage_test_layer(audit .
    bundle_check shimmy_no_x11 install_package_version release_audit test_labels
    ci_release_workflow ci_android_signing ci_format_check ci_commit_msg ci_native_module_lint
    ci_android_apk ci_javadoc_lint ci_tidy_gate ci_layer_audit ci_unit_duration_gate ci_requirements
    # These compile C with Clang or scan the repository in a shell, around 100 ms on a busy host: audit work, not unit work.
    ci_release_scan ci_proof_build ci_playing_roms build_host_tools dep_archive embed_dxil
    pointer_truncation rw_game_gate controller_pak_write_order
    # The MoTech guard reads every source file of the repository.
    motech_guard
    # Runs the scene rules over every tracked file under code/: a whole repository scanner.
    capture_scene_map
    # Runs capture.sh verify three times over stand-in tools: a self test of a script, well over 100 ms.
    capture_check_clip)
# The self test of the parallel runner script. tools/ci/ci.sh leaves names that start with runner_ out of the audit run.
rage_test_layer(audit tests/e2e/runner ci_runner_parallel)
