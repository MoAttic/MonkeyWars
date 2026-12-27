# SPDX-License-Identifier: GPL-3.0-or-later
# The package version of a build, asked of the host tool cmake/tools/package_version.c, which holds the rule.
include_guard(GLOBAL)

# rage_package_version_tool(<out>): the path of the tool, built at configure time.
function(rage_package_version_tool out)
    include("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/host_tool.cmake")
    set(tools "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/tools")
    set(code "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../code")
    rage_host_tool(tool package_version "${tools}/package_version.c" "${tools}/host_run.c" -D_XOPEN_SOURCE=700
        "-I${code}" DEPENDS "${tools}/host_checked.h" "${tools}/host_git.h" "${tools}/host_run.h"
        "${code}/qcommon/com_format.h")
    set(${out} "${tool}" PARENT_SCOPE)
endfunction()

# rage_run_package_version(<version> <deb> <tool> <base> <source dir> <override>): override
# (-DRAGE_PACKAGE_VERSION, a tagged run) wins. <deb> is the Debian form of the version.
function(rage_run_package_version out out_deb tool base source_dir override)
    execute_process(COMMAND "${tool}" "${source_dir}" "${base}" "${override}" OUTPUT_VARIABLE said
        RESULT_VARIABLE status)
    if(NOT status EQUAL 0 OR NOT said MATCHES "^version=([^\n]+)\ndeb=([^\n]+)\n$")
        message(FATAL_ERROR "package version: ${tool} gave no version (${status})")
    endif()
    set(${out} "${CMAKE_MATCH_1}" PARENT_SCOPE)
    set(${out_deb} "${CMAKE_MATCH_2}" PARENT_SCOPE)
endfunction()

# rage_package_version(<version> <deb> <base> <source dir> <override>): the same at configure time.
function(rage_package_version out out_deb base source_dir override)
    rage_package_version_tool(tool)
    rage_run_package_version(version deb "${tool}" "${base}" "${source_dir}" "${override}")
    set(${out} "${version}" PARENT_SCOPE)
    set(${out_deb} "${deb}" PARENT_SCOPE)
endfunction()
