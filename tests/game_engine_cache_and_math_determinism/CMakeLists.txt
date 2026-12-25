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
    add_test(NAME determinism_${name} COMMAND ${target})
    set_tests_properties(determinism_${name} PROPERTIES LABELS unit TIMEOUT 10
        ENVIRONMENT "UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1")
endforeach()
