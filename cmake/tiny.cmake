# SPDX-License-Identifier: GPL-3.0-or-later
# The Tiny benchmark: a fixed scene that the processor draws alone, with no cartridge, window or GPU. It takes two units of
# the renderer, which build a frame without a device, and no library that opens one. The game links none of code/tiny.
# It reads the clocks and the memory peak of Linux.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()
add_library(rage_tiny STATIC
    code/renderer/r_draw.c
    code/renderer/r_main.c
    code/tiny/tiny_bench.c
    code/tiny/tiny_pool.c
    code/tiny/tiny_raster.c
    code/tiny/tiny_scene.c
    code/tiny/tiny_view.c)
target_include_directories(rage_tiny PUBLIC "${PROJECT_SOURCE_DIR}/code")
target_link_libraries(rage_tiny PUBLIC rage_options motech_core motech_render Threads::Threads m)
set_source_files_properties(code/tiny/tiny_bench.c PROPERTIES COMPILE_DEFINITIONS _DEFAULT_SOURCE)
set_source_files_properties(code/tiny/tiny_pool.c PROPERTIES COMPILE_DEFINITIONS _GNU_SOURCE) # the cores of a process
rw_warnings(rage_tiny)
rage_safety(rage_tiny)
add_executable(monkeywars_tiny_bench code/tiny/tiny_main.c)
target_link_libraries(monkeywars_tiny_bench PRIVATE rage_tiny)
rw_warnings(monkeywars_tiny_bench)
rage_safety(monkeywars_tiny_bench)
rage_release_lto(monkeywars_tiny_bench)
