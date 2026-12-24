# SPDX-License-Identifier: GPL-3.0-or-later
# The Controller Pak pages on the real Input plugin and a MoTech engine over an in memory file system: DexDrive load and
# save byte for byte, notes, player names, the nine page trees and a click on every page. It needs no window and no device
# and finishes within 100 ms.
add_executable(test_pak_pages test_pak_pages.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c"
    "${PROJECT_SOURCE_DIR}/code/game/src/MENU/PAK/ACTION/PAK_ACTION.c"
    "${PROJECT_SOURCE_DIR}/tests/binding_menu/menu_seam_stub.c")
target_link_libraries(test_pak_pages PRIVATE "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys>")
target_include_directories(test_pak_pages PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/code/game/include" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_pak_pages PRIVATE UI_ASSET_DIR="${PROJECT_SOURCE_DIR}/code/assets/ui")
rw_warnings(test_pak_pages)
add_test(NAME pak_pages COMMAND test_pak_pages)
set_tests_properties(pak_pages PROPERTIES LABELS unit TIMEOUT 10)
