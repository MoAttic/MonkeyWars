# SPDX-License-Identifier: GPL-3.0-or-later
# Edges of the device, barrel, turret, team wheel, multiplayer and achievement helpers of the real game library.
if(NOT TARGET rw_engine)
    return()
endif()
foreach(name devices_and_barrel_edges multi_and_achieve_edges)
    add_executable(test_${name} test_${name}.c)
    rw_warnings(test_${name})
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(test_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(test_${name} PRIVATE rw_engine)
    # The test stands in for the world around each helper, so its own calls win over the game's.
    target_link_options(test_${name} PRIVATE -Wl,--allow-multiple-definition)
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
