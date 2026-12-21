# SPDX-License-Identifier: GPL-3.0-or-later
# The archive node ids of the menu pointer and the Player Options selector, read against the five cartridge archives.
# It needs the ROMs: with RAGE_INSTALL_ROM_DIR empty it skips (exit 77).
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageMenuPointerIdsTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(RAGE_INSTALL_ROM_DIR "" CACHE PATH "Directory holding baserom.<id>.z64 files for real-ROM installer tests")
set(target test_menu_pointer_ids)
add_executable(${target} test_menu_pointer_ids.c "${root}/code/assets/ui_archive.c")
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/code" "${root}/code/game/include" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE _LANGUAGE_C)
target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME menu_pointer_ids COMMAND ${target} "${RAGE_INSTALL_ROM_DIR}")
set_tests_properties(menu_pointer_ids PROPERTIES LABELS unit SKIP_RETURN_CODE 77)
