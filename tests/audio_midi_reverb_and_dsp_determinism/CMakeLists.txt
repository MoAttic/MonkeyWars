# SPDX-License-Identifier: GPL-3.0-or-later
# Determinism of the audio slice: the real mixer, MIDI player, effect bus and event layer, with no playback device.
# The linker sends malloc, realloc and free through det.c, which fills fresh and released blocks with a poison byte.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()
add_executable(audio_determinism main.c det.c test_mixer.c test_midi.c test_reverb.c test_events.c test_matrix.c
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_json.c")
target_include_directories(audio_determinism PRIVATE "${PROJECT_SOURCE_DIR}/code")
target_link_libraries(audio_determinism PRIVATE rw_audio)
target_link_options(audio_determinism PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc -Wl,--wrap=free)
# The plugin opens a device that test_events.c stands in for, so nothing reaches SDL audio.
target_link_options(audio_determinism PRIVATE -Wl,--wrap=S_OutSdlOpen -Wl,--wrap=S_OutSdlClose
    -Wl,--wrap=S_OutSdlError -Wl,--wrap=S_OutSdlNativeChannels)
rw_warnings(audio_determinism)
foreach(area mixer midi reverb events matrix_cartridge matrix_device)
    add_test(NAME audio_determinism_${area} COMMAND audio_determinism ${area})
    set_tests_properties(audio_determinism_${area} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
