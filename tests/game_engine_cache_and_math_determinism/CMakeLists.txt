# SPDX-License-Identifier: GPL-3.0-or-later
# Determinism of the engine's memory, math and utility units: the real game library, run over poisoned memory in fresh
# processes, has to give one digest.
if(NOT UNIX OR APPLE OR NOT TARGET rw_engine)
    return()
endif()

foreach(name memory math utility)
    set(target "test_determinism_${name}")
    add_executable(${target} "test_determinism_${name}.c")
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine)
    # Each run of a scenario is one entry, read from the table of the source so none can be left out.
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/test_determinism_${name}.c")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
    file(STRINGS "${source}" cases REGEX "^    CASE\\([a-z_]+,")
    set(folder "${CMAKE_CURRENT_BINARY_DIR}/${name}")
    file(MAKE_DIRECTORY "${folder}")
    foreach(line IN LISTS cases)
        string(REGEX REPLACE "^    CASE\\(([a-z_]+),.*$" "\\1" case "${line}")
        set(test determinism_${name}_${case})
        foreach(index RANGE 5)
            add_test(NAME ${test}_run${index} COMMAND ${target} run ${case} ${index} "${folder}")
            set_tests_properties(${test}_run${index} PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_SETUP ${test}
                ENVIRONMENT "UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1")
        endforeach()
        add_test(NAME ${test} COMMAND ${target} check ${case} "${folder}")
        set_tests_properties(${test} PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_REQUIRED ${test})
    endforeach()
endforeach()
