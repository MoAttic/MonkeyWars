# SPDX-License-Identifier: GPL-3.0-or-later
# The flash and the bullet of a gun, from the animation event of the gun in the hand to the rendered pass.
add_executable(test_gun_flash test_gun_flash.c)
rw_warnings(test_gun_flash)
target_include_directories(test_gun_flash PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
# The pack fixture walks its folder tree with nftw.
target_compile_definitions(test_gun_flash PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C _GNU_SOURCE)
# The game headers are older C than the test's own unit.
target_compile_options(test_gun_flash PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_gun_flash PRIVATE rw_engine)
add_test(NAME gun_flash COMMAND test_gun_flash)
set_tests_properties(gun_flash PROPERTIES LABELS unit TIMEOUT 10)
