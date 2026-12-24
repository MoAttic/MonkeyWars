# SPDX-License-Identifier: GPL-3.0-or-later
# No game unit narrows a native pointer through uintptr_t: the check of cmake/pointer_truncation.clang-tidy, run by the real
# clang-tidy. It must first report every line marked TRUNCATES of tests/fixtures/pointer_truncation.c and no other line. Then
# it reads every game unit that names uintptr_t or intptr_t, with the headers it includes, and must report nothing.
# Run with cmake -DCLANG_TIDY=<program> -DINCLUDES=<directories of rw_game, joined by |> -P.
if(NOT CLANG_TIDY)
    message(FATAL_ERROR "pointer truncation: clang-tidy is missing: run tools/ci/install-llvm.sh")
endif()
if(NOT INCLUDES)
    message(FATAL_ERROR "pointer truncation: INCLUDES is required")
endif()
get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(tidy "${CLANG_TIDY}" --experimental-custom-checks "--config-file=${CMAKE_CURRENT_LIST_DIR}/pointer_truncation.clang-tidy"
    --quiet)

set(fixture "${root}/tests/fixtures/pointer_truncation.c")
execute_process(COMMAND ${tidy} "${fixture}" -- --target=x86_64-linux-gnu -std=c23 OUTPUT_VARIABLE out ERROR_VARIABLE err)
file(READ "${fixture}" text)
string(REPLACE ";" "" text "${text}")
string(REPLACE "\n" ";" lines "${text}")
set(number 0)
set(marked 0)
foreach(line IN LISTS lines)
    math(EXPR number "${number} + 1")
    string(FIND "${out}" "pointer_truncation.c:${number}:" reported)
    if(line MATCHES "/\\* TRUNCATES \\*/$")
        math(EXPR marked "${marked} + 1")
        if(reported LESS 0)
            message(FATAL_ERROR "pointer truncation: line ${number} is not reported: ${line}\n${out}\n${err}")
        endif()
    elseif(reported GREATER_EQUAL 0 AND NOT line MATCHES "^#define")
        message(FATAL_ERROR "pointer truncation: clean line ${number} is reported: ${line}\n${out}\n${err}")
    endif()
endforeach()
string(REGEX MATCHALL "error: a native pointer is narrowed" findings "${out}")
list(LENGTH findings count)
if(marked EQUAL 0 OR NOT count EQUAL marked)
    message(FATAL_ERROR "pointer truncation: ${count} findings for ${marked} marked lines\n${out}\n${err}")
endif()

file(GLOB_RECURSE sources "${root}/code/game/src/*.c")
set(units)
foreach(source IN LISTS sources)
    file(READ "${source}" text)
    if(text MATCHES "intptr_t")
        list(APPEND units "${source}")
    endif()
endforeach()
list(LENGTH units unit_count)
if(unit_count EQUAL 0)
    message(FATAL_ERROR "pointer truncation: no game unit under ${root}/code/game/src names uintptr_t")
endif()
string(REPLACE "|" ";" includes "${INCLUDES}")
list(APPEND includes "${root}/tests") # for the unit tests beside the game sources
list(TRANSFORM includes PREPEND "-I")
# A unit that does not parse is an error too, so a missing header never passes as clean code.
execute_process(COMMAND ${tidy} ${units} -- -std=gnu23 -w -DNON_MATCHING -DVERSION_US_REV1 -D_LANGUAGE_C
    -Wno-error=incompatible-pointer-types -Wno-error=int-conversion -Wno-error=incompatible-function-pointer-types ${includes}
    OUTPUT_VARIABLE out ERROR_VARIABLE err RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "pointer truncation: native pointers must stay pointers (${result})\n${out}")
endif()
message(STATUS "pointer truncation: ok, ${marked} fixture lines reported and ${unit_count} game units clean")
