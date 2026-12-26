# SPDX-License-Identifier: GPL-3.0-or-later
# PK3 reading, mod listing and layered VFS semantics over generated trees, and bit identical transcripts of fresh
# processes whose heap and stack are filled with different bytes. POSIX only: it uses symlinks, fork and --wrap.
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
foreach(suite pk3 mods vfs matrix)
    add_test(NAME assets_vfs_determinism_${suite} COMMAND test_assets_vfs_determinism ${suite})
    set_tests_properties(assets_vfs_determinism_${suite} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# The pk3 suite writes its trees to disk and takes over 10 s when a shared runner's disk is busy.
set_tests_properties(assets_vfs_determinism_pk3 PROPERTIES TIMEOUT 60)
