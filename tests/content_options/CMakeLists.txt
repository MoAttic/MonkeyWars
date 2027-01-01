# SPDX-License-Identifier: GPL-3.0-or-later
# Content Options on the real Input plugin over an in memory file system: the two tabs, the one pak of every player, the shelf, a
# copied import with its question, and the profiles that are renamed and deleted. Only the file picker and the copy are faked.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    return()
endif()
add_executable(test_content_options test_content_options.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c"
    "${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c"
    "${PROJECT_SOURCE_DIR}/tests/player_store/load_fake.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/MENU/PAK/ACTION/PAK_ACTION.c"
    "${PROJECT_SOURCE_DIR}/tests/binding_menu/menu_seam_stub.c")
target_link_libraries(test_content_options PRIVATE "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys>")
target_include_directories(test_content_options PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_content_options PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C)
rage_reads_source_tree(test_content_options)
target_compile_options(test_content_options PRIVATE -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
rw_warnings(test_content_options)
add_test(NAME content_options COMMAND test_content_options)
set_tests_properties(content_options PROPERTIES LABELS unit TIMEOUT 10)
