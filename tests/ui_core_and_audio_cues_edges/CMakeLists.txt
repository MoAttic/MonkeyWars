# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the menu UI helpers and of the audio cues, events and debug switches: hostile input, odd window sizes and
# refresh rates, and bounds.
if(NOT TARGET rw_engine OR NOT TARGET rw_audio)
    return()
endif()

add_executable(test_ui_core_widgets_and_theme_edges test_ui_core_widgets_and_theme_edges.c)
target_include_directories(test_ui_core_widgets_and_theme_edges PRIVATE "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/code/ui" "${PROJECT_SOURCE_DIR}/code/game/include" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_ui_core_widgets_and_theme_edges PRIVATE
    UI_ASSET_DIR="${PROJECT_SOURCE_DIR}/code/assets/ui")
target_link_libraries(test_ui_core_widgets_and_theme_edges PRIVATE rw_engine)
rw_warnings(test_ui_core_widgets_and_theme_edges)
add_test(NAME ui_core_widgets_and_theme_edges COMMAND test_ui_core_widgets_and_theme_edges)
set_tests_properties(ui_core_widgets_and_theme_edges PROPERTIES LABELS unit TIMEOUT 10)

# The debug units are compiled here with the switches on, so the gate is tested whatever the tree was configured with.
set(debug_dir "${PROJECT_SOURCE_DIR}/code/debug")
add_executable(test_audio_cues_events_and_debug_edges test_audio_cues_events_and_debug_edges.c
    "${debug_dir}/dbg_boot.c" "${debug_dir}/dbg_probe.c" "${debug_dir}/dbg_switches.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_json.c")
target_include_directories(test_audio_cues_events_and_debug_edges PRIVATE "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_audio_cues_events_and_debug_edges PRIVATE RAGE_DEBUG_SWITCHES=1
    _POSIX_C_SOURCE=200809L)
target_link_libraries(test_audio_cues_events_and_debug_edges PRIVATE rw_audio)
rw_warnings(test_audio_cues_events_and_debug_edges)
add_test(NAME audio_cues_events_and_debug_edges COMMAND test_audio_cues_events_and_debug_edges)
set_tests_properties(audio_cues_events_and_debug_edges PROPERTIES LABELS unit TIMEOUT 10)
