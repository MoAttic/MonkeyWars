# SPDX-License-Identifier: GPL-3.0-or-later
# PK3 reading, mod listing and layered VFS semantics over generated trees, and bit identical transcripts of
# processes whose heap and stack are filled with different bytes. POSIX only: it uses symlinks and --wrap.
if(WIN32 OR ANDROID)
    return()
endif()
add_executable(test_assets_vfs_determinism main.c pk3_suite.c mods_suite.c vfs_suite.c matrix_suite.c)
target_include_directories(test_assets_vfs_determinism PRIVATE "${PROJECT_SOURCE_DIR}/code")
target_compile_definitions(test_assets_vfs_determinism PRIVATE _XOPEN_SOURCE=700)
target_link_libraries(test_assets_vfs_determinism PRIVATE rw_engine)
# Every block the units under test allocate is filled with the poison byte of the run (matrix_suite.c).
target_link_options(test_assets_vfs_determinism PRIVATE "LINKER:--wrap=malloc" "LINKER:--wrap=realloc")
rw_warnings(test_assets_vfs_determinism)
foreach(suite pk3 mods vfs)
    add_test(NAME assets_vfs_determinism_${suite} COMMAND test_assets_vfs_determinism ${suite})
    set_tests_properties(assets_vfs_determinism_${suite} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# Each cell of the matrix is one entry: a poison byte and an order of writing. assets_vfs_determinism_matrix compares
# their transcripts, and a cell it reads that is not listed here fails it.
set(matrix assets_vfs_determinism_matrix)
set(cells "${CMAKE_CURRENT_BINARY_DIR}/cells")
file(MAKE_DIRECTORY "${cells}")
foreach(poison a5 5a)
    foreach(order forwards backwards)
        set(run ${matrix}_${poison}_${order})
        add_test(NAME ${run}
            COMMAND test_assets_vfs_determinism child ${poison} ${order} "${cells}/${poison}-${order}")
        set_tests_properties(${run} PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_SETUP ${matrix})
    endforeach()
endforeach()
add_test(NAME ${matrix} COMMAND test_assets_vfs_determinism matrix "${cells}")
set_tests_properties(${matrix} PROPERTIES LABELS unit TIMEOUT 10 FIXTURES_REQUIRED ${matrix})
# The pk3 suite writes its trees to disk and takes over 10 s when a shared runner's disk is busy.
set_tests_properties(assets_vfs_determinism_pk3 PROPERTIES TIMEOUT 60)
