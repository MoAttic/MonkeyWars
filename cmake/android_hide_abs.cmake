# SPDX-License-Identifier: GPL-3.0-or-later
# Rewrites a generated link script for a shared library (Android): every `name = 0xADDRESS;`
# becomes `HIDDEN(name = 0xADDRESS);` so bionic binds absolute guest data symbols at link time
# without adding the shared library load bias. Function aliases (`a = b;`) stay relocatable.
if(NOT DEFINED INPUT OR NOT DEFINED OUTPUT)
    message(FATAL_ERROR "android_hide_abs.cmake requires -DINPUT=... and -DOUTPUT=...")
endif()
file(READ "${INPUT}" content)
string(REGEX REPLACE
    "(^|\n)([A-Za-z_][A-Za-z0-9_.$]*)[ \t]*=[ \t]*(0[xX][0-9a-fA-F]+)[ \t]*;[ \t]*(\r?\n|$)"
    "\\1HIDDEN(\\2 = \\3);\\4"
    content "${content}")
# Run a second pass for adjacent lines where the first match consumed the newline separator.
string(REGEX REPLACE
    "(^|\n)([A-Za-z_][A-Za-z0-9_.$]*)[ \t]*=[ \t]*(0[xX][0-9a-fA-F]+)[ \t]*;[ \t]*(\r?\n|$)"
    "\\1HIDDEN(\\2 = \\3);\\4"
    content "${content}")
file(WRITE "${OUTPUT}" "${content}")
