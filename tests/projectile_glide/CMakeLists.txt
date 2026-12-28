# SPDX-License-Identifier: GPL-3.0-or-later
# Projectiles follow the frame step, and the particle pass glides them between two built frames.
add_executable(test_projectile_glide test_projectile_glide.c)
rw_warnings(test_projectile_glide)
target_include_directories(test_projectile_glide PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
# The pack fixture walks its folder tree with nftw.
target_compile_definitions(test_projectile_glide PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C _GNU_SOURCE)
# The game headers are older C than the test's own unit.
target_compile_options(test_projectile_glide PRIVATE -w -Werror=incompatible-pointer-types
    -Werror=implicit-function-declaration -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_projectile_glide PRIVATE rw_engine)
add_test(NAME projectile_glide COMMAND test_projectile_glide)
set_tests_properties(projectile_glide PROPERTIES LABELS unit TIMEOUT 10)
