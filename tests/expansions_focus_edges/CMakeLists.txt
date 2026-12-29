# SPDX-License-Identifier: GPL-3.0-or-later
# The Mods & Expansions tab of Content Options keeps its focus across rebuilds: the screen runs in the real registry with real
# pad and pointer input, and REFRESH keeps the cursor while the pack list grows. Only the game side of the seam and the page hooks
# are faked.
if(NOT TARGET rw_engine)
    return()
endif()
set(target test_expansions_focus)
add_executable(${target} test_expansions_focus.c)
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(${target} PRIVATE rw_engine)
# The test's own menu seam wins over the router of rw_game.
target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
rw_warnings(${target})
add_test(NAME expansions_focus COMMAND ${target})
set_tests_properties(expansions_focus PROPERTIES TIMEOUT 10 LABELS unit)
