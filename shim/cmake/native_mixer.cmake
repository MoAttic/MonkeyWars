# SPDX-License-Identifier: GPL-3.0-or-later
# Native mixer shared by component tests and the opt-in game.
include_guard(GLOBAL)
set(native_mixer_dir "${CMAKE_CURRENT_LIST_DIR}/../mixer")
add_library(n64c_native_mixer STATIC
    "${native_mixer_dir}/mixer_adpcm.c"
    "${native_mixer_dir}/mixer_bank.c"
    "${native_mixer_dir}/mixer_ctl.c"
    "${native_mixer_dir}/mixer_tree.c"
    "${native_mixer_dir}/mixer_voice.c"
    "${native_mixer_dir}/mixer_handles.c"
    "${native_mixer_dir}/mixer_scheduler.c"
    "${native_mixer_dir}/mixer_reverb.c"
    "${native_mixer_dir}/mixout.c"
    "${native_mixer_dir}/mixout_route.c"
    "${native_mixer_dir}/mixout_hrtf.c")
if(RAGE_NATIVE_RELEASE_AUDIO)
    target_sources(n64c_native_mixer PRIVATE
        "${native_mixer_dir}/release_audio_bank.c"
        "${native_mixer_dir}/release_audio_bridge.c")
endif()
if(RAGE_NO_SDK_AUDIO)
    target_compile_definitions(n64c_native_mixer PUBLIC RAGE_NO_SDK_AUDIO=1)
    target_sources(n64c_native_mixer PRIVATE
        "${native_mixer_dir}/audio_release_assets.c"
        "${native_mixer_dir}/audio_compact.c"
        "${native_mixer_dir}/audio_players.c")
endif()
target_link_libraries(n64c_native_mixer PUBLIC m)
target_compile_features(n64c_native_mixer PUBLIC c_std_11)
if(N64C_M32 AND NOT ANDROID)
    target_compile_options(n64c_native_mixer PUBLIC -m32)
    target_link_options(n64c_native_mixer PUBLIC -m32)
endif()

if(TARGET SDL3::SDL3-static)
    add_library(n64c_mixout_sdl STATIC "${native_mixer_dir}/mixout_sdl.c")
    target_link_libraries(n64c_mixout_sdl PUBLIC n64c_native_mixer PRIVATE SDL3::SDL3-static)
endif()
