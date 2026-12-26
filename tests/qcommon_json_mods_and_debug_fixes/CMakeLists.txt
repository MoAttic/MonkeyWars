# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile input and boundary checks of the JSON, match seed, mod list, random, hash, tick list, viewport and debug units.
# The test stands in for the MoTech file system, the mod name rule and the SDL main thread call.
if(NOT TARGET motech_core)
    return()
endif()

set(code "${PROJECT_SOURCE_DIR}/code")
set(target test_qcommon_json_mods_and_debug_fixes)
add_executable(${target} test_qcommon_json_mods_and_debug_fixes.c
    "${code}/qcommon/com_json.c" "${code}/qcommon/com_matchcmd.c" "${code}/qcommon/com_matchspec.c"
    "${code}/qcommon/com_rng.c" "${code}/qcommon/com_sha256.c" "${code}/qcommon/com_tick_shot.c"
    "${code}/qcommon/com_surface.c" "${code}/qcommon/pack_mods.c" "${code}/debug/dbg_boot.c"
    "${code}/debug/dbg_probe.c" "${code}/debug/dbg_switches.c")
rage_configure_slice_target(${target})
target_compile_definitions(${target} PRIVATE _POSIX_C_SOURCE=200809L RAGE_DEBUG_SWITCHES=1)
target_include_directories(${target} PRIVATE "${code}" "${code}/qcommon" "${code}/debug" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(${target} PRIVATE rage_options motech_viewport motech_core ${RAGE_SDL_TARGET} m)
rw_warnings(${target})
add_test(NAME qcommon_json_mods_and_debug_fixes COMMAND ${target})
set_tests_properties(qcommon_json_mods_and_debug_fixes PROPERTIES LABELS unit TIMEOUT 10)
