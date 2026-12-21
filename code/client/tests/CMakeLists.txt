# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the sound mixer client (snd_mix.c, snd_commands.c, snd_voices.c, snd_emitters.c).
# cmake/test_discovery.cmake adds this directory after every library exists and labels the tests unit.
if(RAGE_N64COMPAT_ONLY)
    return()
endif()

foreach(module sound_auxiliary sound sound_commands sound_emitters sound_voices)
    string(REGEX REPLACE "^sound_" "" name "${module}")
    add_executable(snd_test_${name} test_${module}.c)
    target_link_libraries(snd_test_${name} PRIVATE rw_common rw_renderer rw_sound rw_input)
    target_include_directories(snd_test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(snd_test_${name})
    add_test(NAME snd_test_${name} COMMAND snd_test_${name})
endforeach()
foreach(module sound_voice_mask sound_emitter_mask)
    string(REGEX REPLACE "^sound_" "" name "${module}")
    add_executable(snd_test_${name} test_${module}.c)
    target_link_libraries(snd_test_${name} PRIVATE rw_sound)
    target_include_directories(snd_test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(snd_test_${name})
    add_test(NAME snd_test_${name} COMMAND snd_test_${name})
endforeach()
