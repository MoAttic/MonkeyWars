# SPDX-License-Identifier: GPL-3.0-or-later
# cmake/embed.cmake takes signed DXIL and any other shader file, and refuses DXIL that Direct3D 12 would refuse at run
# time. Run with cmake -DWORK=<scratch dir> -P.
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

function(embed name text expected)
    file(WRITE "${WORK}/${name}" "${text}")
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DINPUT=${WORK}/${name}" "-DOUTPUT=${WORK}/${name}.h" -DSYMBOL=blob
        -P "${CMAKE_CURRENT_LIST_DIR}/embed.cmake" RESULT_VARIABLE status ERROR_VARIABLE detail)
    # CMake wraps an error message where the path length puts it, so match the words and not the lines.
    string(REGEX REPLACE "[ \n]+" " " detail "${detail}")
    if(expected STREQUAL "taken")
        if(NOT status EQUAL 0 OR NOT EXISTS "${WORK}/${name}.h")
            message(FATAL_ERROR "embed refused ${name}: ${detail}")
        endif()
    elseif(status EQUAL 0 OR NOT detail MATCHES "${expected}" OR EXISTS "${WORK}/${name}.h")
        message(FATAL_ERROR "embed of ${name} did not fail with '${expected}': ${status} ${detail}")
    endif()
endfunction()

string(ASCII 1 one)
string(REPEAT "${one}" 16 signature)
embed(signed.dxil "DXBC${signature}body" taken)
embed(plain.spv "body" taken)
embed(other.dxil "not a container at all" "not a DXIL container")
embed(short.dxil "DXBC" "unsigned DXIL")
# A signature of sixteen zero characters cannot be written as text, so the zero bytes come from a hex file.
file(WRITE "${WORK}/zeros.hex" "")
execute_process(COMMAND sh -c "printf 'DXBC' >\"$1\" && head -c 16 /dev/zero >>\"$1\"" sh "${WORK}/unsigned.dxil"
    COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" "-DINPUT=${WORK}/unsigned.dxil" "-DOUTPUT=${WORK}/unsigned.h" -DSYMBOL=blob
    -P "${CMAKE_CURRENT_LIST_DIR}/embed.cmake" RESULT_VARIABLE status ERROR_VARIABLE detail)
string(REGEX REPLACE "[ \n]+" " " detail "${detail}")
if(status EQUAL 0 OR NOT detail MATCHES "unsigned DXIL")
    message(FATAL_ERROR "embed took unsigned DXIL: ${status} ${detail}")
endif()
