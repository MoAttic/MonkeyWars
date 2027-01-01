# SPDX-License-Identifier: GPL-3.0-or-later
# The audit tools ci/lint builds. A lint tree (RAGE_LINT_TREE) holds these and the MoTech guard and nothing of the game.
include_guard(GLOBAL)
# The host tools and their tests check results with the headers of code/.
include_directories("${CMAKE_CURRENT_SOURCE_DIR}/code")
# rage_git_tool(<name> <folder> <test name> [test args...]): the tool <folder>/<name>.c and its test
# <folder>/test_<name>.c, which holds the tool's source and answers for git.
function(rage_git_tool name folder test)
    add_executable(${name} ${folder}/${name}.c cmake/tools/host_run.c)
    add_executable(test_${name} ${folder}/test_${name}.c)
    target_include_directories(test_${name} PRIVATE tests)
    foreach(target ${name} test_${name})
        target_include_directories(${target} PRIVATE cmake/tools)
        target_compile_definitions(${target} PRIVATE _XOPEN_SOURCE=700)
        target_link_libraries(${target} PRIVATE rage_options)
    endforeach()
    add_test(NAME ${test} COMMAND test_${name} "${CMAKE_CURRENT_BINARY_DIR}/${name}-test" ${ARGN})
    set_tests_properties(${test} PROPERTIES LABELS unit)
endfunction()
if(UNIX AND NOT CMAKE_CROSSCOMPILING)
    rage_git_tool(runtime_overlay_lint tools/ci ci_runtime_overlay_lint "${CMAKE_CURRENT_SOURCE_DIR}")
    rage_git_tool(fatal_lint tools/ci ci_fatal_lint)
    rage_git_tool(layer_audit tools/ci ci_layer_audit)
    rage_git_tool(format_check tools/ci ci_format_check)
    rage_git_tool(requirements_check tools/ci ci_requirements)
endif()
