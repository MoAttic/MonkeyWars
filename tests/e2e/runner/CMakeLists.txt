# SPDX-License-Identifier: GPL-3.0-or-later
# The scenario runner (code/client). Its catalog, statistics and script player are a unit test that needs no game. The
# runner program plays a scenario by hand: ci/runner/run_scenarios.c and docs/Runner.md. The screen and match rules the
# scenarios held are unit tests in tests/runner_flows.
set(runner_dir "${PROJECT_SOURCE_DIR}/code/client")
add_executable(test_runner test_runner.c "${runner_dir}/cl_runner_catalog.c" "${runner_dir}/cl_runner_script.c"
    "${runner_dir}/cl_runner_stats.c" "${PROJECT_SOURCE_DIR}/code/qcommon/com_matchspec.c"
    "${runner_dir}/cl_runner_match.c")
target_include_directories(test_runner PRIVATE "${runner_dir}" "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/sys")
find_package(Threads REQUIRED)
target_link_libraries(test_runner PRIVATE motech_core Threads::Threads)
rw_warnings(test_runner)
add_test(NAME runner_catalog COMMAND test_runner "${CMAKE_CURRENT_SOURCE_DIR}/fps-floors.txt")
set_tests_properties(runner_catalog PROPERTIES LABELS unit TIMEOUT 10)
