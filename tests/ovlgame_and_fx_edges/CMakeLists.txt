# SPDX-License-Identifier: GPL-3.0-or-later
# Edges of the game overlay (code/game/src/OVLGAME) and the effect world (code/game/src/FX): pool exhaustion, match
# state, step lengths of odd refresh rates and values that are not numbers. The real game library runs.
foreach(name ovlgame_pools_and_match_edges fx_ribbons_and_particles_edges)
    add_executable(test_${name} test_${name}.c)
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(test_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(test_${name} PRIVATE rw_engine)
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
