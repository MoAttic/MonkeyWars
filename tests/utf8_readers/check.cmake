# SPDX-License-Identifier: GPL-3.0-or-later
# cmake -DSOURCE=<repository> -P check.cmake
# The bytes of a logical string (motech/utf8.h) have one reader, code/qcommon/com_utf8.h. The rule boundary.utf8-passthrough of the
# MoTech guard reads text and not types, so it misses bytes that go through another pointer first. Here no other file names the
# bytes at all, so there is no such pointer. The second table names the files that turn a letter into a cartridge byte or back.
cmake_minimum_required(VERSION 3.24)
set(row_utf8_bytes code/qcommon/com_utf8.h)
set(row_Com_SlotLetter code/qcommon/com_letters.h code/qcommon/com_pakname.h packaging/native/inst_letters.c)
set(row_Com_SlotOf code/qcommon/com_letters.h code/qcommon/com_pakname.h code/ui/ui_text.c)
set(row_Com_PakNameEncode code/qcommon/com_pakname.h code/ui/screens/pak_card.c)
set(words utf8_bytes Com_SlotLetter Com_SlotOf Com_PakNameEncode)
# A function counts by its call, so a comment may name it.
foreach(function Com_SlotLetter Com_SlotOf Com_PakNameEncode)
    set(call_${function} "(")
endforeach()

file(GLOB_RECURSE sources RELATIVE "${SOURCE}" "${SOURCE}/code/*.c" "${SOURCE}/code/*.h" "${SOURCE}/code/*.H"
    "${SOURCE}/packaging/*.c" "${SOURCE}/packaging/*.h")
list(FILTER sources EXCLUDE REGEX "/tests/")
list(LENGTH sources count)
if(count LESS 100)
    message(FATAL_ERROR "utf8_readers: only ${count} sources under ${SOURCE}")
endif()

set(wrong "")
foreach(source IN LISTS sources)
    file(READ "${SOURCE}/${source}" text)
    foreach(word IN LISTS words)
        string(FIND "${text}" "${word}${call_${word}}" at)
        if(at LESS 0)
            continue()
        endif()
        if(source IN_LIST row_${word})
            list(REMOVE_ITEM row_${word} "${source}")
        else()
            string(APPEND wrong "  ${source} names ${word}\n")
        endif()
    endforeach()
endforeach()
foreach(word IN LISTS words)
    foreach(source IN LISTS row_${word})
        string(APPEND wrong "  ${source} no longer names ${word}\n")
    endforeach()
endforeach()
if(wrong)
    message(FATAL_ERROR "The readers of stored text changed. Read its letters through code/qcommon/com_utf8.h:\n${wrong}")
endif()
