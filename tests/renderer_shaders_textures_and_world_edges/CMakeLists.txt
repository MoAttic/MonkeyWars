# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile inputs for the renderer units that need no window: textures, materials, draws and passes, validators, camera
# math, interpolation, lights, text, the HUD refusals, the image cache and the frame queue.
foreach(name draw view scene)
    set(target test_renderer_edges_${name})
    add_executable(${target} test_${name}_edges.c)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(${target} PRIVATE rw_engine m)
    rw_warnings(${target})
    add_test(NAME renderer_edges_${name} COMMAND ${target})
    set_tests_properties(renderer_edges_${name} PROPERTIES LABELS unit TIMEOUT 60)
endforeach()
