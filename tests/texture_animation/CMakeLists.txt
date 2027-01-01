# SPDX-License-Identifier: GPL-3.0-or-later
# The animated textures of weapons, sprites, ribbons and masks, from the real game library to the rendered pass.
add_executable(test_texture_animation test_texture_animation.c)
rw_warnings(test_texture_animation)
target_include_directories(test_texture_animation PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
# The pack fixture walks its folder tree with nftw.
target_compile_definitions(test_texture_animation PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C _GNU_SOURCE)
# The game headers are older C than the test's own unit.
target_compile_options(test_texture_animation PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_texture_animation PRIVATE rw_engine)
target_link_options(test_texture_animation PRIVATE -Wl,--wrap=G_FrameClockPassed)
add_test(NAME texture_animation COMMAND test_texture_animation)
set_tests_properties(texture_animation PROPERTIES LABELS unit TIMEOUT 10)

# The animation decoders and samplers on short, damaged and out of range input.
add_executable(test_anim_decode test_anim_decode.c)
rw_warnings(test_anim_decode)
target_include_directories(test_anim_decode PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_anim_decode PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_anim_decode PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_anim_decode PRIVATE rw_engine)
add_test(NAME anim_decode COMMAND test_anim_decode)
set_tests_properties(anim_decode PROPERTIES LABELS unit TIMEOUT 10)
