# SPDX-License-Identifier: GPL-3.0-or-later
# Bot decisions, routes and tactical timers over the real game library give the same digest from differently poisoned
# memory. The wall and the respawn placement are stubbed with the GNU linker's --wrap, so this runs on Linux.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

foreach(name targeting navigation tactics sight)
    set(target test_bot_det_${name})
    add_executable(${target} test_bot_det_${name}.c bot_world.c
        "${PROJECT_SOURCE_DIR}/tests/rapid_swaps/rapid_swaps.c")
    rw_warnings(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own units.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types
        -Werror=implicit-function-declaration -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine)
    foreach(stub CCollision_SweepPoint=Bot_SweepPoint Wheel_MeasureWheelClearance=Bot_MeasureClearance
            Player_PlacePlayerForRound=Bot_PlacePlayer
            Scene_GetPlatformRoute=Bot_PatrolRoute Scene_GetPlatformRoutePoint=Bot_PatrolPoint)
        string(REGEX REPLACE "=.*" "" unit "${stub}")
        target_link_options(${target} PRIVATE -Wl,--wrap=${unit} -Wl,--defsym=__wrap_${stub})
    endforeach()
    add_test(NAME bot_det_${name} COMMAND ${target})
    set_tests_properties(bot_det_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
