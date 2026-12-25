# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile input and edge tests of the audio slice: the effect bus and the MIDI player, the command ring and the plugin.
add_executable(test_reverb_and_midi_edges test_reverb_and_midi_edges.c)
add_executable(test_audio_thread_edges test_audio_thread_edges.c "${PROJECT_SOURCE_DIR}/code/qcommon/com_json.c")
target_link_libraries(test_reverb_and_midi_edges PRIVATE rw_audio)
# The ring test starts its consumer with an SDL thread, which every platform of the game has.
target_link_libraries(test_audio_thread_edges PRIVATE rw_audio SDL3::SDL3-static)
rw_warnings(test_reverb_and_midi_edges)
rw_warnings(test_audio_thread_edges)
add_test(NAME audio_deep_reverb_and_midi_edges COMMAND test_reverb_and_midi_edges)
add_test(NAME audio_deep_thread_edges COMMAND test_audio_thread_edges)
set_tests_properties(audio_deep_reverb_and_midi_edges audio_deep_thread_edges PROPERTIES LABELS unit TIMEOUT 10)
# It waits on real threads.
set_tests_properties(audio_deep_thread_edges PROPERTIES LABELS slice)
