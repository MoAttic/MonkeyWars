# SPDX-License-Identifier: GPL-3.0-or-later
# Edge and determinism tests of the native install paths, the desktop setup helpers and the importer refusals. Every ROM,
# pack and program file is synthetic and made at run time below this build folder.
if(NOT RAGE_INSTALL_TEST OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

rage_test_scratch(scratch)
add_custom_target(packaging_edges_tests)

function(packaging_edges_test name)
    set(target test_packaging_edges_${name})
    add_executable(${target} test_${name}.c ${ARGN})
    target_link_libraries(${target} PRIVATE rage_install_test motech_pack rage_options)
    target_compile_definitions(${target} PRIVATE _XOPEN_SOURCE=700)
    rw_warnings(${target})
    add_dependencies(packaging_edges_tests ${target})
    add_test(NAME packaging_edges_${name} COMMAND ${target} "${scratch}")
    set_tests_properties(packaging_edges_${name} PROPERTIES LABELS "install;unit" TIMEOUT 30)
endfunction()

packaging_edges_test(paths)
packaging_edges_test(override)
packaging_edges_test(desktop)
packaging_edges_test(shortcuts)
packaging_edges_test(rom)
packaging_edges_test(assets)
# The interrupted extractions run in this process: the test answers for the installer's death and for other installers.
target_link_options(test_packaging_edges_assets PRIVATE -Wl,--wrap=getpid -Wl,--wrap=kill -Wl,--wrap=_exit)
packaging_edges_test(inbox)
packaging_edges_test(determinism)

# MonkeyWars Setup's own main over a synthetic payload, with Shimmy's wizard replaced by the test.
packaging_edges_test(setup "${PROJECT_SOURCE_DIR}/packaging/native/inst_setup.c")
set_source_files_properties("${PROJECT_SOURCE_DIR}/packaging/native/inst_setup.c" PROPERTIES
    COMPILE_DEFINITIONS "main=packaging_edges_setup_main")
target_link_options(test_packaging_edges_setup PRIVATE "LINKER:--wrap=shimmy_installer_main")
# The linker places the payload's end symbols: the lengths of the blobs of test_setup.c.
target_link_options(test_packaging_edges_setup PRIVATE
    "LINKER:--defsym=rage_setup_game_end=rage_setup_game+20"
    "LINKER:--defsym=rage_setup_defaults_end=rage_setup_defaults+16")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(test_packaging_edges_setup PRIVATE
        "LINKER:--defsym=rage_setup_server_end=rage_setup_server+22")
endif()
