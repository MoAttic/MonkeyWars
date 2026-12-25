# SPDX-License-Identifier: GPL-3.0-or-later
# Stress suite of the audio slice: hostile input, voice churn and numeric edges of the mixer, the MIDI sequencer and the
# cue routing. The events test opens the plugin on SDL's dummy device.
if(NOT TARGET rw_audio)
    return()
endif()
foreach(module mixer midi events)
    set(target audio_stress_${module})
    add_executable(${target} test_${module}_stress.c)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code/audio/tests")
    target_link_libraries(${target} PRIVATE rw_audio)
    rw_warnings(${target})
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES LABELS unit TIMEOUT 60)
endforeach()
target_sources(audio_stress_events PRIVATE "${PROJECT_SOURCE_DIR}/code/qcommon/com_json.c")
set_tests_properties(audio_stress_events PROPERTIES ENVIRONMENT "SDL_AUDIODRIVER=dummy")
