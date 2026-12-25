# SPDX-License-Identifier: GPL-3.0-or-later
# The string, path, command line and config text rules of code/qcommon and code/sys over the real MoTech console and
# config, run once per part and once more as a whole with two different memory fills that must give the same bytes.
set(target test_qcommon_text)
add_executable(${target} test_main.c test_strings.c test_config.c test_paths.c)
target_link_libraries(${target} PRIVATE rw_engine)
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE _POSIX_C_SOURCE=200809L)
rw_warnings(${target})
# The determinism run fills every fresh heap block itself.
target_link_options(${target} PRIVATE "LINKER:--wrap=malloc")

foreach(part strings config paths determinism)
    add_test(NAME qcommon_text_${part} COMMAND ${target} ${part})
    set_tests_properties(qcommon_text_${part} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
