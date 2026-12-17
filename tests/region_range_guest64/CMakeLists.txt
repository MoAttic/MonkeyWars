# SPDX-License-Identifier: GPL-3.0-or-later
# The region range checks of Defs read a region byte count as the address of an absolute symbol. On 64 bit a word read at
# it gave 0, so no address was in any range and the fire states chose no animation. The test links the game's own
# DEFS.c and defines the symbols the way the real link does, as absolute values.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageRegionRangeGuest64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(defs "${root}/code/game/src/ENGINE/DEFS/DEFS.c")
set_source_files_properties("${defs}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_region_range_guest64.c PROPERTIES
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set(target test_region_range_guest64)
add_executable(${target} test_region_range_guest64.c "${defs}")
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
target_link_options(${target} PRIVATE -no-pie -Wl,--gc-sections
    -Wl,--defsym=g_staticDataRegionStart=0x800CD390 -Wl,--defsym=g_staticDataRegionByteCount=0xF641
    -Wl,--defsym=g_staticJumpTableRegionStart=0x800C6AB0 -Wl,--defsym=g_staticJumpTableRegionByteCount=0x655C
    -Wl,--defsym=g_cinemaStateRegionByteCount=0x3B6E
    -Wl,--defsym=addrLow_Libsn_DisableInterrupts=0x80000400 -Wl,--defsym=g_mainCodeRegionByteCount=0xC5E98
    -Wl,--defsym=addrLow_Track_SolveSplineSecondDerivatives=0x80300000 -Wl,--defsym=g_overlayCodeRegionByteCount=0x49794)
add_test(NAME region_range_guest64 COMMAND ${target})
set_tests_properties(region_range_guest64 PROPERTIES LABELS unit)
