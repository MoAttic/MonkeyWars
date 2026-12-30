# SPDX-License-Identifier: GPL-3.0-or-later
# What a computer player seeks, which route it prices cheapest and what it spawns with, over the real game library.
set(suite ai_spawn_weapons_path_costs)
foreach(name pickup_seeking route_costs loadout_difficulty bot_arena determinism)
    set(target test_${suite}_${name})
    add_executable(${target} test_${name}.c "${PROJECT_SOURCE_DIR}/tests/rapid_swaps/rapid_swaps.c")
    rw_warnings(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -Werror=implicit-function-declaration
        -fno-strict-aliasing -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine)
    add_test(NAME ${suite}_${name} COMMAND ${target})
    set_tests_properties(${suite}_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
