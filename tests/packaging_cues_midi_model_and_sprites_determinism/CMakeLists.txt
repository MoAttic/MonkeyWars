# SPDX-License-Identifier: GPL-3.0-or-later
# The pack codecs and the ROM inbox over synthetic inputs: each suite runs in two fresh processes whose heap and stack are
# filled with 0xA5 and 0x5A, and both must fold the same digest. No ROM data anywhere.
# The fill wraps malloc with the GNU linker and each run is this program again through /proc/self/exe.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT TARGET rage_install)
    return()
endif()
set(native "${PROJECT_SOURCE_DIR}/packaging/native")
# The units under test are compiled here so the sanitizer options reach them. The library only supplies what they call.
add_executable(test_packaging_codec_determinism harness.c suite_midi_cues.c suite_model_sprite.c suite_text_inbox.c
    "${native}/inst_cues.c" "${native}/inst_midi.c" "${native}/inst_model.c" "${native}/inst_glb.c"
    "${native}/inst_text.c" "${native}/inst_inbox.c" "${native}/inst_paths.c" "${native}/inst_sprite.c"
    "${native}/inst_texture.c" "${native}/inst_world.c" "${native}/inst_png.c")
# The tests' own units use memmem, mkdtemp, nftw and malloc_usable_size. The units under test keep their own feature set.
set_source_files_properties(harness.c suite_midi_cues.c suite_model_sprite.c suite_text_inbox.c PROPERTIES
    COMPILE_DEFINITIONS _GNU_SOURCE)
target_link_libraries(test_packaging_codec_determinism PRIVATE rage_options rage_install)
target_link_options(test_packaging_codec_determinism PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
rw_warnings(test_packaging_codec_determinism)
if(RAGE_SANITIZERS)
    target_compile_definitions(test_packaging_codec_determinism PRIVATE PACKAGING_UNDER_ASAN)
endif()
foreach(suite midi_cues sound_bank_cuts sound_bank_flips model_glb sprite_texture text_inbox)
    add_test(NAME packaging_codec_determinism_${suite} COMMAND test_packaging_codec_determinism ${suite})
    set_tests_properties(packaging_codec_determinism_${suite} PROPERTIES LABELS unit TIMEOUT 30)
endforeach()
