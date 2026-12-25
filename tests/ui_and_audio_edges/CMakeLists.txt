# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the small UI helpers and of the audio cue table and event layer.
if(NOT TARGET rw_engine)
    return()
endif()

function(edges_test name)
    add_executable(test_${name} test_${name}.c ${ARGN})
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(test_${name})
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endfunction()

edges_test(ui_helpers_edges)
target_compile_definitions(test_ui_helpers_edges PRIVATE UI_ASSET_DIR="${PROJECT_SOURCE_DIR}/code/assets/ui")
target_link_libraries(test_ui_helpers_edges PRIVATE rw_engine)

edges_test(cues_events_edges "${PROJECT_SOURCE_DIR}/code/qcommon/com_json.c")
target_link_libraries(test_cues_events_edges PRIVATE rw_audio)
