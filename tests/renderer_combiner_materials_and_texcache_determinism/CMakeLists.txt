# SPDX-License-Identifier: GPL-3.0-or-later
# Combiner and render state, material dedup, texture and image cache lifecycle and a poisoned memory determinism matrix
# over the real renderer units. No window and no GPU device: the upload side is a stub inside the tests.
set(rcm_prefix renderer_combiner_materials_and_texcache_determinism)
foreach(name state dedup lifecycle matrix)
    set(target test_${rcm_prefix}_${name})
    add_executable(${target} test_${name}.c)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(${target} PRIVATE rw_engine)
    rw_warnings(${target})
    add_test(NAME ${rcm_prefix}_${name} COMMAND ${target})
    set_tests_properties(${rcm_prefix}_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# The matrix fills every new heap byte with a chosen value, so a result that reads uninitialized memory changes.
target_link_options(test_${rcm_prefix}_matrix PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
