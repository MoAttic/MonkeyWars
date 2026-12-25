# SPDX-License-Identifier: GPL-3.0-or-later
# Player motion, profile and actor state boundaries, and the weapon AI modes and camera shake, at slow, odd and very
# fast frame rates. Both run the real game library.
foreach(name player_motion_and_state_edges weaponai_modes_and_shake_edges)
    add_executable(test_${name} test_${name}.c)
    rw_warnings(test_${name})
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(test_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(test_${name} PRIVATE rw_engine)
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
