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

# rage_test_layer(<layer> <source dir> <test>...): the tests of that directory trade unit and install for the layer.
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
    sys_test_pipeline_prewarm sys_test_audio_exit settings_persistence install_x11_dialogs)
rage_test_layer(slice code/common/tests com_test_crash_report com_test_sim_determinism_sweep
    com_test_inputlatch_sweep)
rage_test_layer(slice code/sys/tests sys_test_jobs_stress)
rage_test_layer(slice code/renderer/tests r_test_framequeue_stress)
rage_test_layer(slice code/audio/tests s_test_thread_stress)
rage_test_layer(slice code/common/tests com_test_simloop_stress)
# The tests that read a real ROM (RAGE_DECOMP_ROM, RAGE_INSTALL_ROM_DIR) are slice tests: a fast test mocks the ROM.
rage_test_layer(slice tests/install install_game install_game2 install_module install_world_pack install_media_pack
    install_layout install_packs_no_first_run)
rage_test_layer(slice packaging/native/tests pack_world)
rage_test_layer(slice tests/menu_pointer_ids menu_pointer_ids)
rage_test_layer(slice code/assets/tests assets_test_particle_sounds_rom)
rage_test_layer(slice "${N64C_SHIM_DIR}/tests" n64c_frame_capture n64c_cpak_share)
rage_test_layer(slice code/audio/tests s_test_audio_stall s_test_audio_clock_sweep)

rage_test_layer(audit .
    event_tables mixed_storage_reads turret_track_target shim_source port_clean actor_state_code_words
    packed_word_readers be_word_halves frame_heap_width widget_idle_panel_width debug_flavour bundle_check
    shimmy_no_x11 install_package_version release_audit test_labels
    decomp_prepare decomp_native_link decomp_trace decomp_jobs decomp_unit_step decomp_selection decomp_cache
    ci_release_workflow ci_android_signing ci_format_check ci_commit_msg ci_native_module_lint
    ci_android_apk ci_javadoc_lint ci_tidy_gate ci_layer_audit ci_unit_duration_gate
    particle_graph_overlaps
    # These compile C with Clang or scan the repository in a shell, around 100 ms on a busy host: audit work, not unit work.
    ci_release_scan ci_proof_build ci_guest_gate ci_playing_roms model_bindings build_host_tools dep_archive
    boot_pins prompt_marks particle_packed_cells cue_gain_range region_flags_word pickup_definition_layout
    controller_pak_write_order port_presence_follow decomp_codewords csp_audio_slice
    decomp_prepare_failclosed decomp_image_build decomp_layout glyph_advance weighted_animation double_constants
    respawn_prompt float_tables target_facing_data record_layouts)
rage_test_layer(audit tests/audit64
    audit64_class1_guest_globals audit64_class3_unpinned_set audit64_class6_float_abi)
rage_test_layer(audit "${N64C_SHIM_DIR}/tests"
    n64c_all_rdram_layouts n64c_host_text_words n64c_pose_prototypes n64c_boot_image_elf64 n64c_pickup_ammo_bundle)
