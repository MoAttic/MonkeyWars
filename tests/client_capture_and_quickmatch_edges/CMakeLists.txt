# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile input and boundary cases of code/client: display, frame rate, capture, Quickmatch and the update check.
foreach(name video_and_capture quickmatch_and_update)
    set(target test_client_${name}_edges)
    add_executable(${target} ${target}.c)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(${target} PRIVATE rw_engine)
    # The loopback server of the update suite uses POSIX sockets.
    target_compile_definitions(${target} PRIVATE _POSIX_C_SOURCE=200809L)
    rw_warnings(${target})
    add_test(NAME client_${name}_edges COMMAND ${target})
    set_tests_properties(client_${name}_edges PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
