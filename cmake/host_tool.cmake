# SPDX-License-Identifier: GPL-3.0-or-later
# Build a host C tool at configure time using the build host's C compiler so it runs identically
# under native Linux, Linux -m32, Windows MinGW cross-compiles, and Android NDK cross-compiles.
include_guard(GLOBAL)

function(rage_host_tool out_var name source)
    # The host tools build with the same Clang 23 as the game: the compiler beside the project compiler, never cc or gcc.
    get_filename_component(rage_host_clang_dir "${CMAKE_C_COMPILER}" DIRECTORY)
    find_program(RAGE_HOST_CC NAMES clang-${RAGE_REQUIRED_CLANG_MAJOR} clang HINTS "${rage_host_clang_dir}" REQUIRED
        NO_DEFAULT_PATH
        DOC "Host C compiler for build-time tools")
    set(tool_dir "${CMAKE_BINARY_DIR}/host-tools")
    file(MAKE_DIRECTORY "${tool_dir}")
    set(tool_bin "${tool_dir}/${name}")
    get_filename_component(source "${source}" ABSOLUTE)
    set(inputs "${source}" "${CMAKE_CURRENT_FUNCTION_LIST_FILE}")
    cmake_parse_arguments(PARSE_ARGV 3 host "" "" "DEPENDS;ARGS")
    list(APPEND inputs ${host_DEPENDS})
    set(arguments ${host_UNPARSED_ARGUMENTS} ${host_ARGS})
    foreach(arg IN LISTS arguments)
        if(IS_ABSOLUTE "${arg}" AND EXISTS "${arg}")
            list(APPEND inputs "${arg}")
        endif()
    endforeach()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${inputs})
    set(rebuild OFF)
    foreach(input IN LISTS inputs)
        if("${input}" IS_NEWER_THAN "${tool_bin}")
            set(rebuild ON)
        endif()
    endforeach()
    if(rebuild)
        execute_process(COMMAND "${RAGE_HOST_CC}" -O2 -std=c23 -Wall -Wextra -Werror
            "${source}" -o "${tool_bin}.tmp" ${arguments} COMMAND_ERROR_IS_FATAL ANY)
        file(RENAME "${tool_bin}.tmp" "${tool_bin}")
    endif()
    set(${out_var} "${tool_bin}" PARENT_SCOPE)
endfunction()
