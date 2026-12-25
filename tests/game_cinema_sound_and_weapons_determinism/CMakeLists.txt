# SPDX-License-Identifier: GPL-3.0-or-later
# The cinema track, sound routing and weapon helpers of the real game library answer the same bits on every fresh run.
if(NOT TARGET rw_engine)
    return()
endif()
foreach(name cinema sound weapons)
    set(target test_${name}_determinism)
    add_executable(${target} test_${name}_determinism.c)
    rw_warnings(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine)
    # The test stands in for the pack, the screen, the mixer and the scratch memory, so its own calls win over the game's.
    target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
    add_test(NAME ${name}_determinism COMMAND ${target})
    set_tests_properties(${name}_determinism PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
