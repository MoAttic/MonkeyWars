# SPDX-License-Identifier: GPL-3.0-or-later
# The weapon model choice of the game over the real cvar table: high, original and low for players and computer players.
get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(target test_weapon_detail)
add_executable(${target} test_weapon_detail.c "${root}/code/game/src/DATA/NATIVE/options.c"
    "${root}/code/sys/sys_cvars.c")
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${root}/code" "${root}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -UNDEBUG -idirafter "${root}/code/game/include")
set_source_files_properties(test_weapon_detail.c PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
target_link_libraries(${target} PRIVATE motech_core motech_render m)
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
add_test(NAME weapon_detail COMMAND ${target})
set_tests_properties(weapon_detail PROPERTIES LABELS unit TIMEOUT 10)
