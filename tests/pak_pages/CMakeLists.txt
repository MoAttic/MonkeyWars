# SPDX-License-Identifier: GPL-3.0-or-later
# The Controller Pak pages on the real Input plugin and a MoTech engine over an in memory file system: DexDrive load and
# save byte for byte, player names, the four page trees, a click on every page and the slots no Controller Pak is in. It needs no window and no device
# and finishes within 100 ms.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    return()
endif()
add_executable(test_pak_pages test_pak_pages.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c"
    "${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/MENU/PAK/ACTION/PAK_ACTION.c"
    "${PROJECT_SOURCE_DIR}/tests/binding_menu/menu_seam_stub.c")
target_link_libraries(test_pak_pages PRIVATE "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys>")
target_include_directories(test_pak_pages PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_pak_pages PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C)
rage_reads_source_tree(test_pak_pages)
target_compile_options(test_pak_pages PRIVATE -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
rw_warnings(test_pak_pages)
add_test(NAME pak_pages COMMAND test_pak_pages)
set_tests_properties(pak_pages PROPERTIES LABELS unit TIMEOUT 10)
