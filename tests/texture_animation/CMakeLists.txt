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
add_test(NAME texture_animation COMMAND test_texture_animation)
set_tests_properties(texture_animation PROPERTIES LABELS unit TIMEOUT 10)
