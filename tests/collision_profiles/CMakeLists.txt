# SPDX-License-Identifier: GPL-3.0-or-later
# The collision setup of the boot: the real units fill the collision records the game ships.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(units "${game}/ENGINE/UNICOL/COLLIDE/COLLIDE.c" "${game}/ENGINE/UNICOL/COLLIDE/COLLISION_PROFILES.c"
    "${game}/DATA/NATIVE/canonical_globals.c" "${game}/DATA/NATIVE/effects.c" "${game}/DATA/NATIVE/runtime.c")
set_source_files_properties(${units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
set(target test_collision_profiles)
add_executable(${target} test_collision_profiles.c ${units})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The other functions and tables of these units are dropped with their sections.
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(${target} PRIVATE -Wl,-dead_strip)
else()
    target_link_options(${target} PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(${target} PRIVATE motech_core motech_render)
if(UNIX)
    target_link_libraries(${target} PRIVATE m)
endif()
add_test(NAME collision_profiles COMMAND ${target})
set_tests_properties(collision_profiles PROPERTIES LABELS unit TIMEOUT 10)
