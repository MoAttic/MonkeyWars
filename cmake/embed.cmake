# SPDX-License-Identifier: GPL-3.0-or-later
file(READ "${INPUT}" bytes HEX)
string(REGEX REPLACE "(..)" "0x\\1," bytes "${bytes}")
file(WRITE "${OUTPUT}" "/* Generated shader bytes. */\nalignas(4) static const unsigned char ${SYMBOL}[] = {${bytes}};\n")
