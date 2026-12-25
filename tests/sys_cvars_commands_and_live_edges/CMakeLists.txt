# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile input and boundary tests of code/sys: the cvar table, the run line and the console commands, then the live
# seam, the performance log, the boot font, the first run screen and the world seal.
foreach(name sys_cvars_and_commands_edges sys_live_perf_and_seal_edges)
    add_executable(test_${name} test_${name}.c)
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(test_${name} PRIVATE rw_engine ${RAGE_SDL_TARGET})
    rw_warnings(test_${name})
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
