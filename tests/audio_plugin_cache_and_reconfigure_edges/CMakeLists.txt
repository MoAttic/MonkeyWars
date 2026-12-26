# SPDX-License-Identifier: GPL-3.0-or-later
# Edges of the audio plugin and its SDL output. The plugin suites run the real plugin and mixer over a fake host and a
# fake output, so the test thread is the only consumer of the mixer. The output suite runs the real s_out_sdl.c over fake
# SDL calls and links no SDL, so no device is ever opened.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT TARGET rw_audio)
    return()
endif()

set(audio_tests "${PROJECT_SOURCE_DIR}/code/audio/tests")

foreach(module lifecycle voices cache determinism)
    set(target audio_edges_${module})
    add_executable(${target} test_plugin_${module}.c edge_host.c fake_out.c
        "${PROJECT_SOURCE_DIR}/code/qcommon/com_json.c")
    target_include_directories(${target} PRIVATE "${audio_tests}")
    target_link_libraries(${target} PRIVATE rw_audio)
    rw_warnings(${target})
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
target_link_options(audio_edges_lifecycle PRIVATE "LINKER:--wrap=calloc")
target_link_options(audio_edges_cache PRIVATE "LINKER:--wrap=calloc")
target_link_options(audio_edges_determinism PRIVATE "LINKER:--wrap=malloc")

add_executable(audio_edges_out_sdl test_out_sdl_refusals.c "${PROJECT_SOURCE_DIR}/code/audio/s_out_sdl.c")
target_include_directories(audio_edges_out_sdl PRIVATE "${audio_tests}" "${PROJECT_SOURCE_DIR}/code"
    $<TARGET_PROPERTY:${RAGE_SDL_TARGET},INTERFACE_INCLUDE_DIRECTORIES>)
target_link_libraries(audio_edges_out_sdl PRIVATE rage_options motech_audio m)
target_link_options(audio_edges_out_sdl PRIVATE "LINKER:--wrap=calloc")
rw_warnings(audio_edges_out_sdl)
add_test(NAME audio_edges_out_sdl COMMAND audio_edges_out_sdl)
set_tests_properties(audio_edges_out_sdl PROPERTIES LABELS unit TIMEOUT 10)
