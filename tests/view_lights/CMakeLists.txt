# SPDX-License-Identifier: GPL-3.0-or-later
# The point lights of the views. The real frame switch and the real view setup fill the real slots of effects.c. The functions and
# globals the test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(units "${game}/DATA/NATIVE/effects.c" "${game}/ENGINE/DEFS/DEFS.c" "${game}/ENGINE/DEFS/DEFS_TOGGLESAVEDFLAG.c")
set_source_files_properties(${units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_view_lights test_view_lights.c ${units})
target_include_directories(test_view_lights PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_view_lights PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_view_lights PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
# The scene headers name the pack types of the engine.
target_link_libraries(test_view_lights PRIVATE motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(test_view_lights PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_view_lights PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_view_lights PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_view_lights PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_view_lights PRIVATE m)
endif()
add_test(NAME view_lights COMMAND test_view_lights)
set_tests_properties(view_lights PROPERTIES LABELS unit TIMEOUT 10)
