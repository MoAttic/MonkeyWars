# SPDX-License-Identifier: GPL-3.0-or-later
# Turns a generated GNU ld symbol script (decomp-boot/bindings.ld, image.ld) into a COFF assembly file for lld in MinGW
# mode, which has neither linker scripts nor --defsym. The scripts hold three line forms:
#   NAME = 0xADDRESS;            ->  an absolute symbol (.set)
#   EXTERN(NAME)                 ->  nothing (see below)
#   EXTERN(A) B = A;             ->  /include:A and /alternatename:B=A (B resolves to A when nothing else defines B)
# plus the empty "SECTIONS {} INSERT AFTER .text;" line, which defines nothing. Any other line stops the build.
# Usage: cmake -DINPUT=<script.ld> -DOUTPUT=<script.s> -DPREFIX=<"_" on 32-bit COFF, empty on 64-bit> -P cmake/ld_to_defsym.cmake
file(STRINGS "${INPUT}" lines)
set(symbols)
set(directives)
foreach(line IN LISTS lines)
    if(line MATCHES "^([A-Za-z_0-9.$]+) = (0x[0-9a-fA-F]+);$")
        string(APPEND symbols ".globl ${PREFIX}${CMAKE_MATCH_1}\n.set ${PREFIX}${CMAKE_MATCH_1}, ${CMAKE_MATCH_2}\n")
    elseif(line MATCHES "^EXTERN\\(([A-Za-z_0-9.$]+)\\)$")
        # A bare EXTERN only asks the linker to pull the symbol from an archive when something uses it: compiler runtime
        # helpers (__cmpdi2) that a 64-bit mingw-w64 libgcc does not have would make /include fail the link.
    elseif(line MATCHES "^EXTERN\\(([A-Za-z_0-9.$]+)\\) ([A-Za-z_0-9.$]+) = ([A-Za-z_0-9.$]+);$")
        string(APPEND directives "    .ascii \" -include:${PREFIX}${CMAKE_MATCH_1}\"\n"
            "    .ascii \" -alternatename:${PREFIX}${CMAKE_MATCH_2}=${PREFIX}${CMAKE_MATCH_3}\"\n")
    elseif(NOT line MATCHES "^(SECTIONS \\{\\} INSERT AFTER \\.text;)?$")
        message(FATAL_ERROR "ld_to_defsym: ${INPUT}: unsupported line: ${line}")
    endif()
endforeach()
file(WRITE "${OUTPUT}" "${symbols}\n    .section .drectve,\"dr\"\n${directives}")
