# SPDX-License-Identifier: GPL-3.0-or-later
# The safety profile of MoTech (cmake/MoTechSafety.cmake there) on every target that players run. The flags are those of
# the profile and this game adds none. A bad array index stops the program, in player builds too. Test programs keep the
# warnings of rw_warnings. Include it after cmake/motech.cmake.
include_guard(GLOBAL)
define_property(GLOBAL PROPERTY RAGE_TRAPPED_TARGETS)

# rage_safety(<target>): the whole profile, for the hand written code. A switch over an enumeration names every value there. One
# whose default stands for all other values switches on the (int) of it.
function(rage_safety target)
    motech_lint_profile(TARGET ${target} TIER 0)
    set_property(GLOBAL APPEND PROPERTY RAGE_TRAPPED_TARGETS ${target})
endfunction()

# The POSIX names of the Windows build, a library that cmake/warnings.cmake declares before the profile exists.
if(TARGET rage_win)
    rage_safety(rage_win)
endif()

# rage_prove_traps(): one test for each player target, compiled with the flags of the target, that a bad index stops it.
# A sanitizer build reports the index and has no trap.
function(rage_prove_traps)
    if(NOT UNIX OR MOTECH_SANITIZE_FLAGS)
        return()
    endif()
    get_property(targets GLOBAL PROPERTY RAGE_TRAPPED_TARGETS)
    foreach(target IN LISTS targets)
        add_executable(test_trap_${target} "${PROJECT_SOURCE_DIR}/cmake/test_bounds_trap.c")
        target_compile_options(test_trap_${target} PRIVATE "$<TARGET_PROPERTY:${target},COMPILE_OPTIONS>")
        target_compile_definitions(test_trap_${target} PRIVATE _XOPEN_SOURCE=700)
        add_test(NAME bounds_trap_${target} COMMAND test_trap_${target})
        set_tests_properties(bounds_trap_${target} PROPERTIES TIMEOUT 10 LABELS unit)
    endforeach()
endfunction()
