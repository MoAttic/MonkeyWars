# SPDX-License-Identifier: GPL-3.0-or-later
# ADD CONTENT: what the game gives the content installer of MoTech, the overlay from its opening to the packs that are loaded again, and
# the file table of the mounted packs. The ROMs are the made ones of the installer tests (tests/install). The library of the other
# games is faked with --wrap, so this needs a GNU style linker. cmake/test_layers.cmake names the two that install whole ROMs.
if(NOT RAGE_INSTALL_TEST OR NOT TARGET rw_engine OR NOT UNIX OR APPLE)
    return()
endif()
rage_test_scratch(scratch)
function(add_content_test name)
    cmake_parse_arguments(PARSE_ARGV 1 own "" "" "WRAP;LINK")
    add_executable(test_${name} test_${name}.c)
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${name} PRIVATE _GNU_SOURCE)
    target_link_libraries(test_${name} PRIVATE ${own_LINK} rage_install_test motech_installer)
    foreach(symbol IN LISTS own_WRAP)
        target_link_options(test_${name} PRIVATE "LINKER:--wrap=${symbol}")
    endforeach()
    rw_warnings(test_${name})
    add_test(NAME ${name} COMMAND test_${name} "${RAGE_INSTALL_FIXTURES}" "${scratch}/${name}")
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 30)
endfunction()
add_content_test(add_content_host WRAP moa_mods_install moa_mods_identify)
add_content_test(add_content_overlay LINK rw_engine rw_crash_deps WRAP motech_installer_frame motech_installer_step)
# Only rw_sys calls the installer's content unit here, and GNU ld has already passed the installer by then.
target_link_options(test_add_content_overlay PRIVATE "LINKER:--undefined=inst_content_open")
add_content_test(add_content_files LINK rw_engine rw_crash_deps WRAP motech_vfs_set_fs motech_fs_host)
# Every edition of Rage Wars with every set of Turok packs, added while the game runs, and the ROMs that are refused. A made ROM has
# the digest of the real one.
add_content_test(add_content_matrix LINK rw_engine rw_crash_deps WRAP moa_mods_install moa_mods_identify motech_pack_digest_end)
# The pack of a real cartridge of another game, made as a player adds it, when RAGE_ADD_CONTENT_ROM names one. It skips without.
add_executable(test_add_content_real test_add_content_real.c)
target_include_directories(test_add_content_real PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_add_content_real PRIVATE _GNU_SOURCE)
target_link_libraries(test_add_content_real PRIVATE rage_install motech_installer)
rw_warnings(test_add_content_real)
add_test(NAME add_content_real COMMAND test_add_content_real "${scratch}/add_content_real")
set_tests_properties(add_content_real PROPERTIES LABELS slice TIMEOUT 900 SKIP_RETURN_CODE 77)
