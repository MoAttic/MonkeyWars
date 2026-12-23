# SPDX-License-Identifier: GPL-3.0-or-later
# The every menu visual capture. Its unit test needs no display, no game and no cartridge: it checks the menu matrix
# against the screen sources, the CLI flags and the media checks. The capture itself runs on a Wayland host:
#   python3 capture_every_menu.py --list
#   python3 capture_every_menu.py --sha <build> --bin <monkeywars> --rom <cartridge dump> [--only <group>]
find_package(Python3 COMPONENTS Interpreter QUIET)
if(NOT Python3_Interpreter_FOUND)
    return()
endif()
add_test(NAME visual_menus_matrix COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/test_capture_every_menu.py")
set_tests_properties(visual_menus_matrix PROPERTIES LABELS unit TIMEOUT 60
    ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1")
