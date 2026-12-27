# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile input and determinism tests of the pack model, level and .pk3 readers on synthetic fixtures. The allocator and
# motech_vfs_read are wrapped at link time, so a test can poison memory, fail an allocation, count what stays live and
# serve files from memory. That needs GNU style --wrap.
if(NOT TARGET motech_pack OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()
find_package(Threads REQUIRED)

set(amlp_code "${PROJECT_SOURCE_DIR}/code")
add_library(amlp_support OBJECT support.c fixtures.c "${amlp_code}/assets/pack_model.c"
    "${amlp_code}/assets/pack_level.c" "${amlp_code}/assets/pack_pk3.c" "${amlp_code}/qcommon/com_json.c")
target_include_directories(amlp_support PUBLIC "${amlp_code}" "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(amlp_support PUBLIC _GNU_SOURCE)
target_link_libraries(amlp_support PUBLIC rage_options motech_pack Threads::Threads m)
target_link_options(amlp_support PUBLIC
    "LINKER:--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free,--wrap=motech_vfs_read")
rw_warnings(amlp_support)

foreach(area model level pk3 determinism)
    add_executable(test_amlp_${area} test_${area}.c)
    target_link_libraries(test_amlp_${area} PRIVATE amlp_support)
    rw_warnings(test_amlp_${area})
    add_test(NAME amlp_${area} COMMAND test_amlp_${area})
    set_tests_properties(amlp_${area} PROPERTIES LABELS unit TIMEOUT 20)
endforeach()

# Two separate processes on two different heap fills must give the same digests. Each is one entry, and
# amlp_determinism_processes compares what they wrote.
set(processes amlp_determinism_processes)
set(digests "${CMAKE_CURRENT_BINARY_DIR}/fill.a5" "${CMAKE_CURRENT_BINARY_DIR}/fill.5a")
foreach(index 0 1)
    set(fills a5 5a)
    list(GET fills ${index} fill)
    list(GET digests ${index} digest)
    add_test(NAME ${processes}_${fill} COMMAND test_amlp_determinism run ${fill} "${digest}")
    set_tests_properties(${processes}_${fill} PROPERTIES LABELS unit TIMEOUT 20 FIXTURES_SETUP ${processes})
endforeach()
add_test(NAME ${processes} COMMAND test_amlp_determinism check ${digests})
set_tests_properties(${processes} PROPERTIES LABELS unit TIMEOUT 20 FIXTURES_REQUIRED ${processes})
