# SPDX-License-Identifier: GPL-3.0-or-later
# The script tests of tools/, cmake/ and tools/ci, and the data table checks that need no game build.
rage_host_tool(RAGE_GEN_PROMPT_MARKS gen_prompt_marks tools/gen_prompt_marks.c)

# rage_script_test(<name> <script> [args...]): a shell script test with the unit label.
function(rage_script_test name script)
    add_test(NAME ${name} COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/${script}" ${ARGN})
    set_tests_properties(${name} PROPERTIES LABELS unit)
endfunction()

rage_script_test(test_labels cmake/test_test_labels.sh)
add_test(NAME dep_archive COMMAND "${CMAKE_COMMAND}" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/dep-archive-test"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/test_dep_archive.cmake")
set_tests_properties(dep_archive PROPERTIES LABELS unit)
rage_script_test(frame_heap_width tests/frontend_width.sh heap)
rage_script_test(widget_idle_panel_width tests/frontend_width.sh widget)
foreach(ci publish commit_msg release_workflow match_markers)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/test_${ci}.sh")
        rage_script_test(ci_${ci} tools/ci/test_${ci}.sh)
    endif()
endforeach()
foreach(ci native_module_lint javadoc_lint release_scan android_signing android_apk format_check tidy_gate layer_audit
        unit_duration_gate)
    rage_script_test(ci_${ci} tools/ci/test_${ci}.sh)
endforeach()
rage_script_test(ci_proof_build tools/ci/test_proof_build.sh)
add_test(NAME ci_playing_roms COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_SOURCE_DIR}/tools/ci/test_playing_roms.cmake")
set_tests_properties(ci_playing_roms PROPERTIES LABELS unit)

add_test(NAME weighted_animation COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_weighted_animation.sh"
    --compiler "${CMAKE_C_COMPILER}" --work "${CMAKE_CURRENT_BINARY_DIR}/weighted-animation-tests")
add_test(NAME target_facing_data COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_target_facing_data.sh"
    --work "${CMAKE_CURRENT_BINARY_DIR}/target-facing-data-tests")
add_test(NAME glyph_advance COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_glyph_advance.sh" "${CMAKE_C_COMPILER}")
add_test(NAME prompt_marks COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_prompt_marks.sh" "${RAGE_GEN_PROMPT_MARKS}")
add_test(NAME float_tables COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_float_tables.sh"
    --work "${CMAKE_CURRENT_BINARY_DIR}/float-tables-tests")
add_test(NAME double_constants COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_double_constants.sh"
    --work "${CMAKE_CURRENT_BINARY_DIR}/double-constants-tests")
foreach(table actor_state_code_words particle_packed_cells cue_gain_range mixed_storage_reads region_flags_word
        be_word_halves packed_word_readers pickup_definition_layout port_presence_follow event_tables)
    rage_script_test(${table} tools/test_${table}.sh)
endforeach()
add_test(NAME particle_graph_overlaps COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_particle_graph_overlaps.sh")
add_test(NAME controller_pak_write_order COMMAND "${CMAKE_COMMAND}" -P
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/test_controller_pak_write_order.cmake")
foreach(name weighted_animation target_facing_data glyph_advance prompt_marks float_tables double_constants
        particle_graph_overlaps controller_pak_write_order)
    set_tests_properties(${name} PROPERTIES LABELS unit)
endforeach()
