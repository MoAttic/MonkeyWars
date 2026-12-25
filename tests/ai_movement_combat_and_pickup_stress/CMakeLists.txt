# SPDX-License-Identifier: GPL-3.0-or-later
# The pickup handlers and the movement, stun, targeting and weapon selection units of the real game library at and past
# the edges of their records.
if(NOT TARGET rw_engine)
    return()
endif()
foreach(name pickup_stress ai_stress)
    add_executable(test_${name} test_${name}.c)
    rw_warnings(test_${name})
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(test_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(test_${name} PRIVATE rw_engine)
    # The test stands in for the calls a unit makes, so its own definitions win over the game's.
    target_link_options(test_${name} PRIVATE -Wl,--allow-multiple-definition)
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
