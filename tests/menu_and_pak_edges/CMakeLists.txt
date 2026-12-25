# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile input and boundary cases of the Controller Pak payloads and note file system, and of the menu transition, theme
# and prompt line. No window and no device. Each test finishes within 50 ms.
function(menu_and_pak_edges_test target name)
    add_executable(${target} ${target}.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
        "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/tests")
    rw_warnings(${target})
    add_test(NAME ${name} COMMAND ${target})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endfunction()

menu_and_pak_edges_test(test_pak_and_pfs_edges menu_and_pak_edges_pak)
target_link_libraries(test_pak_and_pfs_edges PRIVATE "$<LINK_GROUP:RESCAN,rw_input,rw_sys>")

menu_and_pak_edges_test(test_mwui_and_prompt_edges menu_and_pak_edges_ui)
target_include_directories(test_mwui_and_prompt_edges PRIVATE "${PROJECT_SOURCE_DIR}/code/ui"
    "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_mwui_and_prompt_edges PRIVATE motech_core motech_pack motech_ui motech_render motech_input
    "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys>" Threads::Threads m)
target_compile_definitions(test_mwui_and_prompt_edges PRIVATE UI_ASSET_DIR="${PROJECT_SOURCE_DIR}/code/assets/ui")
