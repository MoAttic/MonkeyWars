# SPDX-License-Identifier: GPL-3.0-or-later
# cmake -DINPUT=<file> -DOUTPUT=<header> -DSYMBOL=<name> -P cmake/embed.cmake
file(READ "${INPUT}" bytes HEX)
# Direct3D 12 refuses DXIL that carries no signature, only when the game starts: a container is "DXBC" and then the
# sixteen signature bytes, which DXC leaves zero when its signer is missing.
if(INPUT MATCHES "[.]dxil$")
    string(SUBSTRING "${bytes}00000000000000000000000000000000000000000" 0 40 head)
    if(NOT head MATCHES "^44584243")
        message(FATAL_ERROR "embed: ${INPUT} is not a DXIL container")
    endif()
    string(SUBSTRING "${head}" 8 32 signature)
    if(signature STREQUAL "00000000000000000000000000000000")
        message(FATAL_ERROR "embed: ${INPUT} is unsigned DXIL, which Direct3D 12 refuses")
    endif()
endif()
string(REGEX REPLACE "(..)" "0x\\1," bytes "${bytes}")
file(WRITE "${OUTPUT}" "/* Generated shader bytes. */\nalignas(4) static const unsigned char ${SYMBOL}[] = {${bytes}};\n")
