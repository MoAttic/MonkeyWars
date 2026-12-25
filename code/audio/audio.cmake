# SPDX-License-Identifier: GPL-3.0-or-later
# The audio slice: rw_audio is the MoTech Audio plugin, the pull mixer, the MIDI sample bank player and the SDL device.
# Include after cmake/slices.cmake. The tests sit in code/audio/tests.
include_guard(GLOBAL)

set(rw_audio_dir "${CMAKE_CURRENT_LIST_DIR}")
add_library(rw_audio STATIC
    "${rw_audio_dir}/s_cues.c"
    "${rw_audio_dir}/s_events.c"
    "${rw_audio_dir}/s_midi.c"
    "${rw_audio_dir}/s_mixer.c"
    "${rw_audio_dir}/s_out_sdl.c"
    "${rw_audio_dir}/s_output.c"
    "${rw_audio_dir}/s_pack_cues.c"
    "${rw_audio_dir}/s_plugin.c"
    "${rw_audio_dir}/s_reverb.c"
    "${rw_audio_dir}/s_thread.c")
rage_configure_slice_target(rw_audio)
target_link_libraries(rw_audio PUBLIC m PRIVATE SDL3::SDL3-static)
rw_warnings(rw_audio)

if(BUILD_TESTING)
    add_subdirectory("${rw_audio_dir}/tests")
endif()
