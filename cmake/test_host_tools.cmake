# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.28)
set(work "${CMAKE_CURRENT_BINARY_DIR}/host-tool-tests")
file(MAKE_DIRECTORY "${work}")
file(WRITE "${work}/payload" "ABC")
file(REMOVE "${work}/payload.c") # an earlier run's output must not stand in for this one
execute_process(COMMAND "${EMBED}" --input "${work}/payload" --output "${work}/payload.c" --symbol asset
    COMMAND_ERROR_IS_FATAL ANY)
file(READ "${work}/payload.c" generated)
if(NOT generated MATCHES "asset_data.*0x41, 0x42, 0x43,.*asset_size = 3u;")
    message(FATAL_ERROR "Embedded bytes or size changed: ${generated}")
endif()

execute_process(COMMAND "${CMAKE_COMMAND}" -E env LC_ALL=C LC_FUTURE=arbitrary LANGUAGE=fr LANG=C CCACHE_DIR=cache
    sh "${CMAKE_CURRENT_LIST_DIR}/../tools/build_env.sh" sh "${CMAKE_CURRENT_LIST_DIR}/../tools/build_env.sh"
    sh -c [=[test "$CCACHE_DIR" = cache && test "$LANG" = en_US.UTF-8 && test -z "${LC_ALL+x}${LC_FUTURE+x}${LANGUAGE+x}"]=]
    COMMAND_ERROR_IS_FATAL ANY)
