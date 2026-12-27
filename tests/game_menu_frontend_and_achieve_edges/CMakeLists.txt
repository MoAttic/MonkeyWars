# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile ids, scores, texts, times and screen sizes against the achievement, menu and frontend units of the game library.
if(NOT TARGET rw_engine)
    return()
endif()
foreach(name achieve_frontend menu_screens)
    set(target "test_edges_${name}")
    add_executable(${target} "test_${name}.c")
    rw_warnings(${target})
    target_compile_features(${target} PRIVATE c_std_23)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine m)
    # The tests record the draws, the pack sections and the match start, so their calls win over the game's.
    target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
    if(name STREQUAL "achieve_frontend")
        target_link_options(${target} PRIVATE "LINKER:--wrap=abort")
    endif()
    add_test(NAME game_edges_${name} COMMAND ${target})
    set_tests_properties(game_edges_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
