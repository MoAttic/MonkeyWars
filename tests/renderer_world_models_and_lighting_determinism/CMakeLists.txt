# SPDX-License-Identifier: GPL-3.0-or-later
# Determinism of the real renderer units on fake platforms: world passes, lighting, and models with split screen HUDs.
# The link wraps malloc and realloc so determinism.h can poison the heap of each fresh run.
foreach(name world lighting models)
    set(target test_renderer_${name}_determinism)
    add_executable(${target} test_${name}_determinism.c)
    rw_warnings(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    # malloc_usable_size and the asm labels of the wrappers.
    target_compile_definitions(${target} PRIVATE _GNU_SOURCE)
    target_link_options(${target} PRIVATE -Wl,--wrap=malloc,--wrap=realloc)
    add_test(NAME renderer_${name}_determinism COMMAND ${target})
    set_tests_properties(renderer_${name}_determinism PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
target_link_libraries(test_renderer_world_determinism PRIVATE rw_renderer)
target_link_libraries(test_renderer_lighting_determinism PRIVATE rw_renderer)
target_link_libraries(test_renderer_models_determinism PRIVATE rw_engine)
