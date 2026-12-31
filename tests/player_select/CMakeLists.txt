# SPDX-License-Identifier: GPL-3.0-or-later
# Player Select on the real Input plugin and a MoTech engine over an in memory file system: the players of a shared pak, the
# turns of one to eight players, the cursor, the names and the saves. It needs no window and no device and
# finishes within 100 ms.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    return()
endif()
add_executable(test_player_select test_player_select.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/MENU/PAK/ACTION/PAK_ACTION.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/PLAYERSTORE/HONORS_PLAYER.c"
    "${PROJECT_SOURCE_DIR}/tests/player_store/load_fake.c"
    "${PROJECT_SOURCE_DIR}/tests/binding_menu/menu_seam_stub.c")
target_link_libraries(test_player_select PRIVATE "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys>")
target_include_directories(test_player_select PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_player_select PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C)
rage_reads_source_tree(test_player_select)
target_compile_options(test_player_select PRIVATE -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
rw_warnings(test_player_select)
add_test(NAME player_select COMMAND test_player_select)
set_tests_properties(player_select PROPERTIES LABELS unit TIMEOUT 10)
