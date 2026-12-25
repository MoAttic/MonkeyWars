# SPDX-License-Identifier: GPL-3.0-or-later
# Model submission of code/renderer on a fake GPU: articulated parts, texture animation, pass joining and determinism
# under poisoned memory. The heap fill and the allocation faults need the --wrap option of the ELF and MinGW linkers.
if(APPLE OR MSVC)
    return()
endif()
set(suite renderer_models_suite)
add_executable(test_${suite} harness.c main.c test_batching.c test_determinism.c test_rigging.c)
target_include_directories(test_${suite} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_${suite} PRIVATE rw_engine)
target_link_options(test_${suite} PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
rw_warnings(test_${suite})
foreach(group rigging batching determinism)
    add_test(NAME renderer_model_rigs_${group} COMMAND test_${suite} ${group})
    set_tests_properties(renderer_model_rigs_${group} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
