# SPDX-License-Identifier: GPL-3.0-or-later
# World sections, texture conversion and cartridge and pack verification of the installer, on synthetic inputs only.
# The installer sources are built again here so the sanitizer build instruments them (the shipped library does not).
install_library(rage_pwtc "${install_generated}/inst_facts.c")
target_link_libraries(rage_pwtc PUBLIC rage_options)
foreach(name world texture cart_pack)
    add_executable(test_pwtc_${name} test_pwtc_${name}.c pwtc_wrap.c)
    rw_warnings(test_pwtc_${name})
    target_compile_definitions(test_pwtc_${name} PRIVATE _GNU_SOURCE)
    target_link_libraries(test_pwtc_${name} PRIVATE rage_pwtc)
    # malloc: poisoned fresh memory. inst_png_free: also releases the private chunk it leaves behind.
    target_link_options(test_pwtc_${name} PRIVATE "LINKER:--wrap=malloc" "LINKER:--wrap=inst_png_free")
    add_test(NAME pwtc_${name} COMMAND test_pwtc_${name} WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(pwtc_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
