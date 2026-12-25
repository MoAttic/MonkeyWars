# SPDX-License-Identifier: GPL-3.0-or-later
# Determinism of the engine's animation, polytrak, spline, visibility and list units: each scenario runs twice over
# differently poisoned memory and must give the same digest. The real units come from the game library.
foreach(name polytrak spline world)
    set(target test_anim_determinism_${name})
    add_executable(${target} test_${name}.c)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types
        -Werror=implicit-function-declaration -UNDEBUG -fno-strict-aliasing
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine)
    add_test(NAME anim_determinism_${name} COMMAND ${target})
    set_tests_properties(anim_determinism_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
