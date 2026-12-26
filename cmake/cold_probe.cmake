# SPDX-License-Identifier: GPL-3.0-or-later
# Runs a program as on its first start on a machine: with an empty home and an empty shader cache, made anew for every run,
# so a warm cache never hides a slow first start. Run with cmake -DPROBE=<program> -DWORK=<scratch dir> -P.
# A program that exits 77 found no device. Its own line says so and the test's SKIP_REGULAR_EXPRESSION reads it.
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/home" "${WORK}/cache" "${WORK}/data")
file(GLOB left LIST_DIRECTORIES true "${WORK}/cache/*" "${WORK}/home/*")
if(left)
    message(FATAL_ERROR "the cache is not empty before the run: ${left}")
endif()
# Mesa reads its own folder variable before the XDG one, so both name the empty folder.
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "HOME=${WORK}/home" "XDG_CACHE_HOME=${WORK}/cache"
        "XDG_DATA_HOME=${WORK}/data" "MESA_SHADER_CACHE_DIR=${WORK}/cache" "${PROBE}"
    WORKING_DIRECTORY "${WORK}" RESULT_VARIABLE status)
file(REMOVE_RECURSE "${WORK}")
if(NOT status EQUAL 0 AND NOT status EQUAL 77)
    message(FATAL_ERROR "the program failed on a cold start: ${status}")
endif()
