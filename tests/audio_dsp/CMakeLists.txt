# SPDX-License-Identifier: GPL-3.0-or-later
# Layer 1: the audio output helpers (code/sys/audio_dsp.h) on their own, no device and no SDL. Each test is under 100 ms.
add_executable(test_audio_dsp test_audio_dsp.c)
target_include_directories(test_audio_dsp PRIVATE "${PROJECT_SOURCE_DIR}/code")
if(UNIX)
    target_link_libraries(test_audio_dsp PRIVATE m)
endif()
rw_warnings(test_audio_dsp)
add_test(NAME audio_dsp COMMAND test_audio_dsp "${CMAKE_CURRENT_BINARY_DIR}")
set_tests_properties(audio_dsp PROPERTIES LABELS unit TIMEOUT 5)
