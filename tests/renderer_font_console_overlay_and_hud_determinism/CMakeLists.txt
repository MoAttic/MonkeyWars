# SPDX-License-Identifier: GPL-3.0-or-later
# Determinism of the renderer's font, console, HUD and interpolation units. Every scenario runs in forked processes whose
# heap and stack are filled with two different bytes, and the digests of those runs must agree. The linker routes malloc
# and realloc through the test so the fill also reaches the allocations of the renderer library.
if(WIN32 OR APPLE)
    return()
endif()
add_executable(test_renderer_determinism determinism.c det_console.c det_font.c det_hud.c det_interp.c)
target_include_directories(test_renderer_determinism PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_options(test_renderer_determinism PRIVATE -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_renderer_determinism PRIVATE rw_engine)
target_link_options(test_renderer_determinism PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
rw_warnings(test_renderer_determinism)
foreach(suite font console hud interp)
    add_test(NAME renderer_determinism_${suite} COMMAND test_renderer_determinism ${suite})
    set_tests_properties(renderer_determinism_${suite} PROPERTIES LABELS unit TIMEOUT 30)
endforeach()
