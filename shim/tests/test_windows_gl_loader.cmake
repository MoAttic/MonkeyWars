# SPDX-License-Identifier: GPL-3.0-or-later
execute_process(COMMAND "${NM}" --undefined-only "${ARCHIVE}"
    OUTPUT_VARIABLE symbols COMMAND_ERROR_IS_FATAL ANY)
string(REGEX MATCHALL "[^ \t\r\n]*BindFramebuffer[^ \t\r\n]*" names "${symbols}")
if(NOT names)
    message(FATAL_ERROR "No framebuffer reference in ${ARCHIVE}")
endif()
foreach(name IN LISTS names)
    if(NOT name MATCHES "__glewBindFramebuffer")
        message(FATAL_ERROR "Expected GLEW framebuffer reference, found ${name}")
    endif()
endforeach()
