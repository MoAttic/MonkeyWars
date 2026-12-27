# SPDX-License-Identifier: GPL-3.0-or-later
# The frontend menus, options, owner records and Controller Pak pages over the real game library give one digest whatever
# memory held before. Each run is a process of its own with a poisoned stack and heap, so the suite needs glibc.
if(NOT TARGET rw_engine OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    return()
endif()
set(input "${PROJECT_SOURCE_DIR}/code/input")
foreach(name setup profiles options pak)
    set(target test_frontend_${name}_determinism)
    add_executable(${target} test_${name}_determinism.c)
    rw_warnings(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests"
        "${input}" "${input}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C _DEFAULT_SOURCE
        UI_ASSET_DIR="${PROJECT_SOURCE_DIR}/code/assets/ui")
    # The game headers are older C than the test's own units.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine)
    # The stand ins of a test win over the units of the game library.
    target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
    # Every run of the matrix in det.h is one entry: each seed at each point under each fill. The entry
    # frontend_<name>_determinism compares what they wrote, and a run that is not listed here fails it.
    set(test frontend_${name}_determinism)
    set(folder "${CMAKE_CURRENT_BINARY_DIR}/${name}")
    file(MAKE_DIRECTORY "${folder}")
    foreach(seed RANGE 1)
        foreach(point RANGE 6)
            foreach(fill RANGE 1)
                set(run ${test}_${seed}_${point}_${fill})
                add_test(NAME ${run} COMMAND ${target} run ${seed} ${point} ${fill} "${folder}")
                set_tests_properties(${run} PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_SETUP ${test})
            endforeach()
        endforeach()
    endforeach()
    add_test(NAME ${test} COMMAND ${target} check "${folder}")
    set_tests_properties(${test} PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_REQUIRED ${test})
endforeach()
foreach(name options pak)
    target_sources(test_frontend_${name}_determinism PRIVATE "${input}/tests/in_test_support.c")
endforeach()
