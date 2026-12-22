# SPDX-License-Identifier: GPL-3.0-or-later
# Boots the engine on a pack imported from the us-rev1 ROM (RAGE_TEST_ROM): the installer converts the cartridge into a
# fresh folder, the five MonkeyWars plugins register, ten fixed ticks run and every level opens. Without the ROM the test
# skips with 77. cmake/test_discovery.cmake labels the test e2e.
if(NOT TARGET rage_install_test)
    return()
endif()
add_executable(e2e_boot_pack test_boot_pack.c)
target_include_directories(e2e_boot_pack PRIVATE "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(e2e_boot_pack PRIVATE rw_engine rage_install_test ${RAGE_SDL_TARGET})
rw_warnings(e2e_boot_pack)
add_test(NAME boot_pack_ten_ticks COMMAND e2e_boot_pack "${CMAKE_CURRENT_BINARY_DIR}/work")
set_tests_properties(boot_pack_ten_ticks PROPERTIES TIMEOUT 900 LABELS "e2e;slice" SKIP_RETURN_CODE 77
    ENVIRONMENT "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy")
