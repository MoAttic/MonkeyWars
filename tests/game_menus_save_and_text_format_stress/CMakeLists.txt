# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile input on the menu, multiplayer setup and Controller Pak units of the real game library: ports, notes and slots out
# of range, corrupt card directories, short text buffers, numbers that are no number and odd screen sizes. They need no
# window and no device.
foreach(name pak menu multi)
    set(target test_game_menus_hostile_${name})
    add_executable(${target} test_hostile_${name}.c)
    rw_warnings(${target})
    target_link_libraries(${target} PRIVATE rw_engine)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    add_test(NAME game_menus_hostile_${name} COMMAND ${target})
    set_tests_properties(game_menus_hostile_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
