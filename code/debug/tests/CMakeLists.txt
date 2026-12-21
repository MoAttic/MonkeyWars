# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the debug subsystem: the probes and the TAS recorder.
# cmake/test_discovery.cmake adds this directory after the shim and labels the tests unit. They run against the compat
# library, so a build without it skips them.
if(NOT TARGET n64compat)
    return()
endif()

# The code and shim include roots, so a test names its units as debug/... and the shim's units as core/....
function(dbg_test_paths target)
    target_include_directories(${target} PRIVATE "${N64C_SHIM_DIR}" "${PROJECT_SOURCE_DIR}/code")
endfunction()

# The probes of the debug flavour: the test links the debug start and the switch reader the debug flavour links, whatever
# flavour n64compat is.
if(NOT WIN32)
    add_executable(dbg_test_probe test_probe.c ../dbg_boot.c ../dbg_switches.c)
    target_compile_definitions(dbg_test_probe PRIVATE RAGE_DEBUG_SWITCHES=1)
    target_link_libraries(dbg_test_probe PRIVATE n64compat)
    dbg_test_paths(dbg_test_probe)
    target_compile_options(dbg_test_probe PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME dbg_test_probe COMMAND dbg_test_probe)
endif()

# The TAS test drives the diagnostic controls directly. Its own switch reader satisfies the symbol before the linker
# considers the package archive, and it links the units of the debug flavour whatever flavour n64compat is (dbg_public.h).
add_executable(dbg_test_tas test_tas.c)
target_link_libraries(dbg_test_tas PRIVATE n64compat)
dbg_test_paths(dbg_test_tas)
target_compile_options(dbg_test_tas PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
add_test(NAME dbg_test_tas COMMAND dbg_test_tas)
target_sources(dbg_test_tas PRIVATE ../dbg_switches.c ../dbg_tas.c)
target_compile_definitions(dbg_test_tas PRIVATE RAGE_DEBUG_SWITCHES=1)
