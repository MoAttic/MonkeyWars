# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.28)
set(work "${CMAKE_CURRENT_BINARY_DIR}/host-tool-tests")
file(MAKE_DIRECTORY "${work}")
file(WRITE "${work}/symbols.ld" "a = 0x01;\nb$1=0Xab;\nc.2 = 0xFF;\nalias = a;\nd=0x0;")
execute_process(COMMAND "${CMAKE_COMMAND}" "-DINPUT=${work}/symbols.ld" "-DOUTPUT=${work}/hidden.ld"
    -P "${CMAKE_CURRENT_LIST_DIR}/android_hide_abs.cmake" COMMAND_ERROR_IS_FATAL ANY)
file(READ "${work}/hidden.ld" actual)
if(NOT actual STREQUAL "HIDDEN(a = 0x01);\nHIDDEN(b$1 = 0Xab);\nHIDDEN(c.2 = 0xFF);\nalias = a;\nHIDDEN(d = 0x0);")
    message(FATAL_ERROR "Unexpected Android linker symbols: ${actual}")
endif()

file(WRITE "${work}/payload" "ABC")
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
