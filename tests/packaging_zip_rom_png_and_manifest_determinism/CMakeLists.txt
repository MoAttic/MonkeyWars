# SPDX-License-Identifier: GPL-3.0-or-later
# Determinism of the native packaging helpers: every area runs twice, with the heap and stack filled with 0xA5 and then
# 0x5A, and both reports must match byte for byte. All data is synthetic. The fill wraps malloc with the GNU linker.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT RAGE_INSTALL_TEST)
    return()
endif()

add_executable(test_packaging_determinism det_main.c det_zip.c det_rom.c det_png.c det_icon.c det_manifest.c)
target_link_libraries(test_packaging_determinism PRIVATE rage_install_instrumented rage_options)
target_compile_definitions(test_packaging_determinism PRIVATE _XOPEN_SOURCE=700)
target_link_options(test_packaging_determinism PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
rw_warnings(test_packaging_determinism)
foreach(area zip rom png icon manifest)
    add_test(NAME packaging_determinism_${area} COMMAND test_packaging_determinism ${area})
    set_tests_properties(packaging_determinism_${area} PROPERTIES LABELS "unit" TIMEOUT 60)
endforeach()
