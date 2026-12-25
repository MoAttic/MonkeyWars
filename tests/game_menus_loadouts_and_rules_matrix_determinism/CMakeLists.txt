# SPDX-License-Identifier: GPL-3.0-or-later
# Match rules, loadouts, arena and unlock rules, bot setup and the match start wipe over the real game library, and the
# determinism of that path across poisoned memory. The screen stack, the audio, the heap, the world and the draw stream of
# the random numbers are faked, so those calls of the test win over the game's.
if(NOT TARGET rw_engine)
    return()
endif()
set(target test_game_menus_matrix)
add_executable(${target} main.c seam.c rules.c loadouts.c bots.c determinism.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own units.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine)
target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
foreach(area rules loadouts bots determinism)
    add_test(NAME game_menus_matrix_${area} COMMAND ${target} ${area})
    set_tests_properties(game_menus_matrix_${area} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
