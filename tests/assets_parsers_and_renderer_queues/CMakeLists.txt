# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile binary inputs of the pack parsers, and the boundaries of the renderer queues, caches, lights and interpolation.
find_package(Threads REQUIRED)

# The parsers over a VFS the test fakes: only the MoTech headers, none of its code, as assets_test_pack_bounds does.
set(assets "${PROJECT_SOURCE_DIR}/code/assets")
add_executable(test_assets_binary_parsers_edges test_assets_binary_parsers_edges.c
    "${assets}/pack_png.c" "${assets}/pack_pk3.c" "${assets}/pack_texture.c" "${assets}/pack_model.c"
    "${assets}/pack_level.c" "${assets}/anim_clip.c" "${assets}/model_events.c" "${assets}/particle_sounds.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_json.c")
target_include_directories(test_assets_binary_parsers_edges PRIVATE "${PROJECT_SOURCE_DIR}/code" "${assets}/tests"
    "${PROJECT_SOURCE_DIR}/tests"
    "$<TARGET_PROPERTY:motech_pack,INTERFACE_INCLUDE_DIRECTORIES>"
    "$<TARGET_PROPERTY:motech_core,INTERFACE_INCLUDE_DIRECTORIES>")
target_compile_definitions(test_assets_binary_parsers_edges PRIVATE _GNU_SOURCE)
target_link_libraries(test_assets_binary_parsers_edges PRIVATE rage_options Threads::Threads m)

add_executable(test_renderer_queues_and_interp_edges test_renderer_queues_and_interp_edges.c)
target_include_directories(test_renderer_queues_and_interp_edges PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_renderer_queues_and_interp_edges PRIVATE _GNU_SOURCE)
target_link_libraries(test_renderer_queues_and_interp_edges PRIVATE rw_engine rage_options Threads::Threads)

foreach(name assets_binary_parsers_edges renderer_queues_and_interp_edges)
    rw_warnings(test_${name})
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 20)
endforeach()
