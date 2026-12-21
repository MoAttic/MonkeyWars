# SPDX-License-Identifier: GPL-3.0-or-later
# Native mixer shared by component tests and the opt-in game.
include_guard(GLOBAL)
set(native_mixer_dir "${CMAKE_CURRENT_LIST_DIR}/../mixer")
add_library(n64c_native_mixer STATIC
    "${native_mixer_dir}/s_adpcm.c"
    "${native_mixer_dir}/s_bank.c"
    "${native_mixer_dir}/s_ctl.c"
    "${native_mixer_dir}/s_tree.c"
    "${native_mixer_dir}/s_synth.c"
    "${native_mixer_dir}/s_handles.c"
    "${native_mixer_dir}/s_reverb.c"
    "${native_mixer_dir}/s_out.c"
    "${native_mixer_dir}/s_out_route.c"
    "${native_mixer_dir}/s_out_hrtf.c")
if(RAGE_NATIVE_RELEASE_AUDIO)
    target_sources(n64c_native_mixer PRIVATE
        "${native_mixer_dir}/s_audio_bank.c"
        "${native_mixer_dir}/s_audio_bridge.c")
endif()
target_sources(n64c_native_mixer PRIVATE
    "${native_mixer_dir}/s_release_assets.c"
    "${native_mixer_dir}/s_compact.c"
    "${native_mixer_dir}/s_players.c")
target_link_libraries(n64c_native_mixer PUBLIC m)
target_compile_features(n64c_native_mixer PUBLIC c_std_11)
if(N64C_M32 AND NOT ANDROID)
    target_compile_options(n64c_native_mixer PUBLIC -m32)
    target_link_options(n64c_native_mixer PUBLIC -m32)
endif()

if(TARGET SDL3::SDL3-static)
    add_library(n64c_mixout_sdl STATIC "${native_mixer_dir}/s_out_sdl.c")
    target_link_libraries(n64c_mixout_sdl PUBLIC n64c_native_mixer PRIVATE SDL3::SDL3-static)
endif()
