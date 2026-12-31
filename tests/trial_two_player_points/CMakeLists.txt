# SPDX-License-Identifier: GPL-3.0-or-later
# What two players score, from the start of the match to its end, over the real game library: every Trial of the cartridge up to the
# record of the win, and the rooms of The Netherscape, where the players always count together.
if(NOT TARGET rw_engine)
    return()
endif()
foreach(name trial_two_player_points netherscape_shared_count)
    set(target test_${name})
    add_executable(${target} ${target}.c)
    rw_warnings(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine)
    # The test stands in for the screens, the sound, the level data and the wound of a hit.
    target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
    add_test(NAME ${name} COMMAND ${target})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
