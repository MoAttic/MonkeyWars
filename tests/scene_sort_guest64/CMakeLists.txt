# SPDX-License-Identifier: GPL-3.0-or-later
# Scene_DrawTransparentObjects on 64 bit must pack SortEntry as 8 bytes so PpDecom_QuickSortRecords
# with stride 8 sorts by distance descending without corrupting 64 bit object pointers.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageSceneSortGuest64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(scene_draw "${root}/code/game/src/ENGINE/SCENE/SCENE_DRAWTRANSPARENTOBJECTS.c")
set(scene_cmp "${root}/code/game/src/ENGINE/SCENE/SCENE_FINDTRACKEDACTORS.c")
set(qsort "${root}/code/game/src/ENGINE/PPDECOM/PPDECOM_QUICKSORTRECORDS.c")
set_source_files_properties("${scene_draw}" "${scene_cmp}" "${qsort}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_scene_sort_guest64.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(target test_scene_sort_guest64)
add_executable(${target} test_scene_sort_guest64.c "${scene_draw}" "${scene_cmp}" "${qsort}")
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_libraries(${target} PRIVATE m)
target_link_options(${target} PRIVATE
    -Wl,--gc-sections
    -Wl,--defsym=g_scene_SwapDistanceSortEntriesEntry=Scene_SwapDistanceSortEntries
    -Wl,--defsym=g_scene_CompareDistanceDescendingEntry=Scene_CompareDistanceDescending)
add_test(NAME scene_sort_guest64 COMMAND ${target})
set_tests_properties(scene_sort_guest64 PROPERTIES LABELS unit)
