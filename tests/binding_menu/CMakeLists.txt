# SPDX-License-Identifier: GPL-3.0-or-later
# The Game Bindings editor over the binds of config.cfg and the player screens over it, on the real Input plugin and a
# MoTech engine over an in memory file system. They need no window and no device and finish within 100 ms each.
add_executable(test_binding_menu test_binding_menu.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
target_link_libraries(test_binding_menu PRIVATE "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys>")
target_include_directories(test_binding_menu PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/tests")
rw_warnings(test_binding_menu)
add_test(NAME binding_menu COMMAND test_binding_menu)
set_tests_properties(binding_menu PROPERTIES LABELS unit TIMEOUT 10)

add_executable(test_players_screens test_players_screens.c menu_seam_stub.c
    "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
target_link_libraries(test_players_screens PRIVATE "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys>")
target_include_directories(test_players_screens PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/code/game/include" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_players_screens PRIVATE UI_ASSET_DIR="${PROJECT_SOURCE_DIR}/code/assets/ui")
rw_warnings(test_players_screens)
add_test(NAME players_screens COMMAND test_players_screens)
set_tests_properties(players_screens PROPERTIES LABELS unit TIMEOUT 10)
