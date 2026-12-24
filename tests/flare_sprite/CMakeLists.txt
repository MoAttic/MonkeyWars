# SPDX-License-Identifier: GPL-3.0-or-later
# A lens flare whose sprites cannot be drawn. The real flare and the real sprite drawer run over a recorded resource cache
# and HUD. The functions the test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(units "${game}/CAMERA/GSKY/SKY_DRAWLENSFLARE.c" "${game}/ONSCRN/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.c")
set_source_files_properties(${units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_flare_sprite test_flare_sprite.c ${units})
target_include_directories(test_flare_sprite PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_flare_sprite PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_flare_sprite PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
# The scene headers name the pack types of the engine.
target_link_libraries(test_flare_sprite PRIVATE motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(test_flare_sprite PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_flare_sprite PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_flare_sprite PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_flare_sprite PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_flare_sprite PRIVATE m)
endif()
add_test(NAME flare_sprite COMMAND test_flare_sprite)
set_tests_properties(flare_sprite PROPERTIES LABELS unit TIMEOUT 10)
