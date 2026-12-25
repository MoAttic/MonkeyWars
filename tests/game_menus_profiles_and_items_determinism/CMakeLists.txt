# SPDX-License-Identifier: GPL-3.0-or-later
# Repeatable menu, frontend, item menu, HUD and native table output over the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
set(target test_game_menus_profiles_and_items_determinism)
add_executable(${target} test_game_menus_profiles_and_items_determinism.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -Werror=implicit-function-declaration
    -UNDEBUG -fno-strict-aliasing -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine)
# The test stands in for the renderer, the clock, the options and the arena, so its own calls win over the game's.
target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME game_menus_profiles_and_items_determinism COMMAND ${target})
set_tests_properties(game_menus_profiles_and_items_determinism PROPERTIES LABELS unit TIMEOUT 10)
