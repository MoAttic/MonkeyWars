# SPDX-License-Identifier: GPL-3.0-or-later
# The sound mixer shared by component tests and the opt-in game: rw_mixer and, with SDL3, rw_mixer_sdl.
include_guard(GLOBAL)
set(rw_mixer_dir "${CMAKE_CURRENT_LIST_DIR}")
add_library(rw_mixer STATIC
    "${rw_mixer_dir}/s_adpcm.c"
    "${rw_mixer_dir}/s_bank.c"
    "${rw_mixer_dir}/s_ctl.c"
    "${rw_mixer_dir}/s_tree.c"
    "${rw_mixer_dir}/s_synth.c"
    "${rw_mixer_dir}/s_handles.c"
    "${rw_mixer_dir}/s_reverb.c"
    "${rw_mixer_dir}/s_out.c"
    "${rw_mixer_dir}/s_out_route.c"
    "${rw_mixer_dir}/s_out_hrtf.c")
if(RAGE_NATIVE_RELEASE_AUDIO)
    target_sources(rw_mixer PRIVATE
        "${rw_mixer_dir}/s_audio_bank.c"
        "${rw_mixer_dir}/s_audio_bridge.c")
endif()
target_sources(rw_mixer PRIVATE
    "${rw_mixer_dir}/s_release_assets.c"
    "${rw_mixer_dir}/s_compact.c"
    "${rw_mixer_dir}/s_players.c")
target_link_libraries(rw_mixer PUBLIC m)
target_compile_features(rw_mixer PUBLIC c_std_11)
if(N64C_M32 AND NOT ANDROID)
    target_compile_options(rw_mixer PUBLIC -m32)
    target_link_options(rw_mixer PUBLIC -m32)
endif()

if(TARGET SDL3::SDL3-static)
    add_library(rw_mixer_sdl STATIC "${rw_mixer_dir}/s_out_sdl.c")
    target_link_libraries(rw_mixer_sdl PUBLIC rw_mixer PRIVATE SDL3::SDL3-static)
endif()
