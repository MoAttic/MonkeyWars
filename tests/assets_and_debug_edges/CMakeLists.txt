# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile and boundary inputs of the asset parsers, the debug switches and probe, and the video report window.
# Each test compiles the units it drives. The asset test fakes the VFS, so it takes only the MoTech headers.
set(code "${PROJECT_SOURCE_DIR}/code")

function(edges_test name)
    add_executable(test_${name} test_${name}.c ${ARGN})
    target_include_directories(test_${name} PRIVATE "${code}" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${name} PRIVATE _POSIX_C_SOURCE=200809L)
    target_link_libraries(test_${name} PRIVATE rage_options)
    rw_warnings(test_${name})
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endfunction()

edges_test(assets_parsers_edges "${code}/assets/anim_clip.c" "${code}/assets/model_events.c"
    "${code}/assets/particle_sounds.c" "${code}/assets/pack_model.c" "${code}/assets/pack_texture.c"
    "${code}/assets/pack_png.c" "${code}/qcommon/com_json.c")
target_include_directories(test_assets_parsers_edges PRIVATE
    "$<TARGET_PROPERTY:motech_pack,INTERFACE_INCLUDE_DIRECTORIES>"
    "$<TARGET_PROPERTY:motech_core,INTERFACE_INCLUDE_DIRECTORIES>")
target_link_libraries(test_assets_parsers_edges PRIVATE m)

edges_test(debug_and_video_edges "${code}/debug/dbg_boot.c" "${code}/debug/dbg_switches.c" "${code}/debug/dbg_probe.c")
target_compile_definitions(test_debug_and_video_edges PRIVATE RAGE_DEBUG_SWITCHES=1)
