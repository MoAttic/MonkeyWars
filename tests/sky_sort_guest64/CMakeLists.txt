# SPDX-License-Identifier: GPL-3.0-or-later
# Sky_DrawDepthSortedSceneEffects on 64 bit must pack near[4] and far[4] as N64cGuestPtr arrays
# so PpDecom_QuickSortRecords with stride 4 sorts by depth without corrupting 64 bit pointers.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageSkySortGuest64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(sky "${root}/code/game/src/CAMERA/SKY/SKY.c")
set(qsort "${root}/code/game/src/ENGINE/PPDECOM/PPDECOM_QUICKSORTRECORDS.c")
set_source_files_properties("${sky}" "${qsort}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_sky_sort_guest64.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(target test_sky_sort_guest64)
set(native_sky "${root}/shim/render/native_sky.c")
set_source_files_properties("${native_sky}" PROPERTIES INCLUDE_DIRECTORIES "${root}/shim;${root}/code")
add_executable(${target} test_sky_sort_guest64.c "${sky}" "${qsort}" "${native_sky}")
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/code" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_libraries(${target} PRIVATE m)
target_link_options(${target} PRIVATE
    -Wl,--gc-sections
    -Wl,--defsym=Sky_SwapEntryCallback=Sky_SwapEntries
    -Wl,--defsym=Sky_CompareRotorSpeedsDescendingCallback=Sky_CompareRotorSpeedsDescending
    -Wl,--defsym=Sky_CompareRotorSpeedsAscendingCallback=Sky_CompareRotorSpeeds)
add_test(NAME sky_sort_guest64 COMMAND ${target})
set_tests_properties(sky_sort_guest64 PROPERTIES LABELS unit)
