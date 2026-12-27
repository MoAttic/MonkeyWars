# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile input and boundary cases of code/client: display, frame rate, capture, Quickmatch and the update check.
foreach(name video_and_capture quickmatch_and_update)
    set(target test_client_${name}_edges)
    add_executable(${target} ${target}.c)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(${target} PRIVATE rw_engine)
    # The fake server of the update suite needs the POSIX socket declarations under strict C23.
    target_compile_definitions(${target} PRIVATE _POSIX_C_SOURCE=200809L)
    rw_warnings(${target})
    add_test(NAME client_${name}_edges COMMAND ${target})
    set_tests_properties(client_${name}_edges PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# The HTTP client runs against a fake server at the socket calls (tests/fake_server.h), which needs a linker with
# --wrap and POSIX sockets.
if(NOT WIN32 AND NOT APPLE)
    set(target test_client_quickmatch_and_update_edges)
    target_compile_definitions(${target} PRIVATE UPDATE_FAKE_SERVER)
    foreach(symbol socket connect poll getsockopt send recv __recv_chk SDL_GetTicks)
        target_link_options(${target} PRIVATE "LINKER:--wrap=${symbol}")
    endforeach()
endif()
