# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the audio subsystem: the sound mixer, the output route, the clock and the release audio bridge.
# cmake/test_discovery.cmake adds this directory after the shim and labels the tests unit. They run against the compat
# library, so a build without it skips them.

# The lock-free OS audio thread seam (s_thread.c). The stress test pushes a million records across two threads and runs
# the seam against its 1 ms thread, so cmake/test_layers.cmake moves it to the slice layer. It needs the native build.
if(NOT RAGE_N64COMPAT_ONLY)
    foreach(module thread thread_stress)
        add_executable(s_test_${module} test_s_${module}.c)
        target_link_libraries(s_test_${module} PRIVATE rw_sthread)
        target_include_directories(s_test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
        rw_warnings(s_test_${module})
        add_test(NAME s_test_${module} COMMAND s_test_${module})
    endforeach()
    set_tests_properties(s_test_thread_stress PROPERTIES TIMEOUT 120)
endif()

if(NOT TARGET n64compat)
    return()
endif()

# The code and shim include roots, so a test names its units as audio/... and the shim's boot headers as boot/....
function(s_test_paths target)
    target_include_directories(${target} PRIVATE "${N64C_SHIM_DIR}" "${PROJECT_SOURCE_DIR}/code")
endfunction()

# The 32 bit SSE flags the clock tests build with.
function(s_test_m32 target)
    if(N64C_M32 AND NOT ANDROID)
        target_compile_options(${target} PRIVATE -m32 -msse2 -mfpmath=sse)
        target_link_options(${target} PRIVATE -m32)
    endif()
endfunction()

add_executable(s_test_audio_game_heap test_audio_game_heap.c ../s_game_heap.c)
target_link_libraries(s_test_audio_game_heap PRIVATE n64compat)
s_test_paths(s_test_audio_game_heap)
target_compile_options(s_test_audio_game_heap PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME s_test_audio_game_heap COMMAND s_test_audio_game_heap)

# The ring and clock model, compiled once for every audio clock test with the same flags. The frame decoupling test of
# the shim links it too.
if(NOT RAGE_DECOMP_COVERAGE)
    add_library(s_test_snd_dma OBJECT ../snd_dma.c)
    s_test_paths(s_test_snd_dma)
    target_compile_options(s_test_snd_dma PRIVATE -Wall -Wextra -Werror)
    if(N64C_M32 AND NOT ANDROID)
        target_compile_options(s_test_snd_dma PRIVATE -m32 -msse2 -mfpmath=sse)
    endif()

    add_executable(s_test_sample_clock test_sample_clock.c)
    s_test_paths(s_test_sample_clock)
    target_compile_options(s_test_sample_clock PRIVATE -Wall -Wextra -Werror)
    s_test_m32(s_test_sample_clock)
    add_test(NAME s_test_sample_clock COMMAND s_test_sample_clock)
    set_tests_properties(s_test_sample_clock PROPERTIES TIMEOUT 30)

    add_executable(s_test_audio_clock test_audio_clock.c $<TARGET_OBJECTS:s_test_snd_dma>)
    s_test_paths(s_test_audio_clock)
    target_compile_options(s_test_audio_clock PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(s_test_audio_clock PRIVATE m)
    s_test_m32(s_test_audio_clock)
    add_test(NAME s_test_audio_clock COMMAND s_test_audio_clock)
    set_tests_properties(s_test_audio_clock PROPERTIES TIMEOUT 10)
    add_test(NAME s_test_audio_clock_sweep COMMAND s_test_audio_clock --sweep)
    set_tests_properties(s_test_audio_clock_sweep PROPERTIES LABELS slice TIMEOUT 60)

    add_executable(s_test_audio_stall test_audio_stall.c $<TARGET_OBJECTS:s_test_snd_dma>)
    s_test_paths(s_test_audio_stall)
    target_compile_options(s_test_audio_stall PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(s_test_audio_stall PRIVATE m)
    s_test_m32(s_test_audio_stall)
    add_test(NAME s_test_audio_stall COMMAND s_test_audio_stall)
    set_tests_properties(s_test_audio_stall PROPERTIES TIMEOUT 30)

    add_executable(s_test_audio_burst test_audio_burst.c $<TARGET_OBJECTS:s_test_snd_dma>)
    s_test_paths(s_test_audio_burst)
    target_compile_options(s_test_audio_burst PRIVATE -Wall -Wextra -Werror)
    s_test_m32(s_test_audio_burst)
    add_test(NAME s_test_audio_burst COMMAND s_test_audio_burst)
    set_tests_properties(s_test_audio_burst PROPERTIES TIMEOUT 10)

    if(TARGET SDL3::SDL3-static AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING)
        add_executable(s_test_audio_recovery test_audio_recovery.c ../snd_dma.c)
        s_test_paths(s_test_audio_recovery)
        target_compile_options(s_test_audio_recovery PRIVATE -Wall -Wextra -Werror)
        target_link_libraries(s_test_audio_recovery PRIVATE SDL3::SDL3-static m)
        s_test_m32(s_test_audio_recovery)
        add_test(NAME s_test_audio_recovery COMMAND s_test_audio_recovery)
        set_tests_properties(s_test_audio_recovery PROPERTIES ENVIRONMENT "SDL_AUDIODRIVER=dummy" TIMEOUT 10)
    endif()
endif()

# The game's sound slot pan, compiled under the decomp's own guest macros (cmake/decomp.cmake).
if(N64C_M32 AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(s_test_sound_slot_pan test_sound_slot_pan.c)
    target_include_directories(s_test_sound_slot_pan PRIVATE "${PROJECT_SOURCE_DIR}/code/game/include"
                               "${N64C_SHIM_DIR}/boot" "${N64C_SHIM_DIR}" "${PROJECT_SOURCE_DIR}/code")
    target_compile_options(s_test_sound_slot_pan PRIVATE -include "${N64C_SHIM_DIR}/boot/native.h"
        -fno-strict-aliasing -ffunction-sections -fdata-sections -Werror)
    target_link_options(s_test_sound_slot_pan PRIVATE -Wl,--gc-sections)
    add_test(NAME s_test_sound_slot_pan COMMAND s_test_sound_slot_pan)
endif()

include("${PROJECT_SOURCE_DIR}/code/audio/mixer.cmake")
foreach(t mixer_adpcm mixer_tree mixer_voices)
    add_executable(s_test_${t} test_${t}.c)
    target_link_libraries(s_test_${t} PRIVATE rw_mixer)
    s_test_paths(s_test_${t})
    target_compile_options(s_test_${t} PRIVATE -Wall -Wextra -Werror)
    add_test(NAME s_test_${t} COMMAND s_test_${t})
endforeach()
add_executable(s_test_mixout_layout test_mixout_layout.c)
target_link_libraries(s_test_mixout_layout PRIVATE rw_mixer)
s_test_paths(s_test_mixout_layout)
if(TARGET rw_mixer_sdl)
    target_link_libraries(s_test_mixout_layout PRIVATE rw_mixer_sdl)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING)
        target_link_libraries(s_test_mixout_layout PRIVATE SDL3::SDL3-static)
        target_link_options(s_test_mixout_layout PRIVATE
            -Wl,--wrap=SDL_OpenAudioDeviceStream -Wl,--wrap=SDL_ResumeAudioStreamDevice
            -Wl,--wrap=SDL_PauseAudioStreamDevice)
        target_compile_definitions(s_test_mixout_layout PRIVATE TEST_MIXOUT_RESAMPLING)
    endif()
endif()
target_compile_options(s_test_mixout_layout PRIVATE -Wall -Wextra -Werror)
add_test(NAME s_test_mixout_layout COMMAND s_test_mixout_layout)
set_tests_properties(s_test_mixout_layout PROPERTIES ENVIRONMENT "SDL_AUDIODRIVER=dummy")
foreach(t mixout_route mixout_hrtf)
    add_executable(s_test_${t} test_${t}.c)
    target_link_libraries(s_test_${t} PRIVATE rw_mixer)
    s_test_paths(s_test_${t})
    target_compile_options(s_test_${t} PRIVATE -Wall -Wextra -Werror)
    add_test(NAME s_test_${t} COMMAND s_test_${t})
endforeach()
# These three build without the warning flags they have always built with.
foreach(t mixer_dry_wet mixer_handles mixer_reverb)
    add_executable(s_test_${t} test_${t}.c)
    target_link_libraries(s_test_${t} PRIVATE rw_mixer)
    s_test_paths(s_test_${t})
    add_test(NAME s_test_${t} COMMAND s_test_${t})
endforeach()

if(RAGE_NATIVE_RELEASE_AUDIO)
    target_compile_definitions(s_test_mixer_adpcm PRIVATE RAGE_NATIVE_RELEASE_AUDIO=1)
    add_executable(s_test_release_audio_bridge test_release_audio_bridge.c)
    target_link_libraries(s_test_release_audio_bridge PRIVATE rw_mixer)
    s_test_paths(s_test_release_audio_bridge)
    add_test(NAME s_test_release_audio_bridge COMMAND s_test_release_audio_bridge)
    add_executable(s_test_release_audio_bank test_release_audio_bank.c)
    target_link_libraries(s_test_release_audio_bank PRIVATE rw_mixer)
    s_test_paths(s_test_release_audio_bank)
    target_compile_options(s_test_release_audio_bank PRIVATE -Wall -Wextra -Werror -UNDEBUG)
    add_test(NAME s_test_release_audio_bank COMMAND s_test_release_audio_bank
        "${CMAKE_CURRENT_BINARY_DIR}/release-audio-bank.z64")
endif()

add_executable(s_test_release_audio_runtime test_release_audio_runtime.c ../s_audio_runtime.c)
target_link_libraries(s_test_release_audio_runtime PRIVATE rw_mixer n64compat)
s_test_paths(s_test_release_audio_runtime)
target_compile_options(s_test_release_audio_runtime PRIVATE -Wall -Wextra -Werror -UNDEBUG)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID)
    target_link_options(s_test_release_audio_runtime PRIVATE -no-pie)
endif()
add_test(NAME s_test_release_audio_runtime COMMAND s_test_release_audio_runtime)

if(TARGET rw_mixer_sdl AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING)
    add_executable(s_test_audio_hotplug test_audio_hotplug.c ../s_audio_runtime.c)
    target_link_libraries(s_test_audio_hotplug PRIVATE rw_mixer rw_mixer_sdl n64compat SDL3::SDL3-static Threads::Threads)
    s_test_paths(s_test_audio_hotplug)
    target_link_options(s_test_audio_hotplug PRIVATE
        -no-pie
        -Wl,--wrap=SDL_InitSubSystem
        -Wl,--wrap=SDL_QuitSubSystem
        -Wl,--wrap=SDL_GetAudioPlaybackDevices
        -Wl,--wrap=SDL_GetAudioDeviceName
        -Wl,--wrap=SDL_GetAudioDeviceFormat
        -Wl,--wrap=SDL_OpenAudioDeviceStream
        -Wl,--wrap=SDL_ResumeAudioStreamDevice
        -Wl,--wrap=SDL_GetAudioStreamDevice
        -Wl,--wrap=SDL_PutAudioStreamData
        -Wl,--wrap=SDL_DestroyAudioStream)
    target_compile_options(s_test_audio_hotplug PRIVATE -Wall -Wextra -Werror -UNDEBUG)
    add_test(NAME s_test_audio_hotplug COMMAND s_test_audio_hotplug)
    set_tests_properties(s_test_audio_hotplug PROPERTIES TIMEOUT 20)
endif()

add_executable(s_test_audio_release_assets test_audio_release_assets.c ../s_release_assets.c)
s_test_paths(s_test_audio_release_assets)
target_compile_features(s_test_audio_release_assets PRIVATE c_std_11)
target_compile_options(s_test_audio_release_assets PRIVATE -Wall -Wextra -Werror)
add_test(NAME s_test_audio_release_assets COMMAND s_test_audio_release_assets)

add_executable(s_test_audio_players test_audio_players.c)
target_link_libraries(s_test_audio_players PRIVATE rw_mixer)
s_test_paths(s_test_audio_players)
target_compile_options(s_test_audio_players PRIVATE -Wall -Wextra -Werror)
add_test(NAME s_test_audio_players COMMAND s_test_audio_players "${CMAKE_CURRENT_BINARY_DIR}/audio-players.pcm")

foreach(t audio_loudness audio_envelope_gain)
    add_executable(s_test_${t} test_${t}.c)
    target_link_libraries(s_test_${t} PRIVATE rw_mixer)
    s_test_paths(s_test_${t})
    target_compile_options(s_test_${t} PRIVATE -Wall -Wextra -Werror)
    add_test(NAME s_test_${t} COMMAND s_test_${t})
endforeach()

# One source, two runs: the game players and the sequence pitch.
foreach(t audio_game_players audio_sequence_pitch)
    add_executable(s_test_${t} test_audio_game_players.c ../s_game_players.c ../../assets/asset_handle.c)
    target_link_libraries(s_test_${t} PRIVATE rw_mixer)
    s_test_paths(s_test_${t})
    target_include_directories(s_test_${t} PRIVATE "${PROJECT_SOURCE_DIR}/code/sys/n64")
    target_compile_options(s_test_${t} PRIVATE -Wall -Wextra -Werror
        -iquote "${PROJECT_SOURCE_DIR}/code/game/include" -msse2 -mfpmath=sse)
endforeach()
add_test(NAME s_test_audio_game_players COMMAND s_test_audio_game_players)
add_test(NAME s_test_audio_sequence_pitch COMMAND s_test_audio_sequence_pitch sequence-pitch)

# The Linux fixture links the real sound backend against controlled SDL calls.
if(TARGET SDL3::SDL3-static AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING)
    add_executable(s_test_audio_device test_audio_device.c)
    target_include_directories(s_test_audio_device PRIVATE $<TARGET_PROPERTY:SDL3::SDL3-static,INTERFACE_INCLUDE_DIRECTORIES>)
    s_test_paths(s_test_audio_device)
    target_compile_options(s_test_audio_device PRIVATE -Wall -Wextra -Werror -UNDEBUG)
    target_link_options(s_test_audio_device PRIVATE -Wl,--wrap=pthread_cond_wait)
    target_link_libraries(s_test_audio_device PRIVATE n64compat)
    add_test(NAME s_test_audio_device COMMAND s_test_audio_device)
endif()
