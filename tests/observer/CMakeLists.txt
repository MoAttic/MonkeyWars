# SPDX-License-Identifier: GPL-3.0-or-later
# The achievement service over the memory of the game. test_window reads every address of the public notes on the cartridge out of the
# variables of the port. test_service runs the real plugin of the engine with its worker thread against the service and the disk that
# the plugin brings for its own tests. Nothing opens a socket.
if(NOT TARGET rw_engine)
    return()
endif()
set(plugin "${motech_SOURCE_DIR}/plugins/retroachievements")
foreach(name IN ITEMS window service)
    set(target test_observer_${name})
    add_executable(${target} test_${name}.c)
    target_compile_features(${target} PRIVATE c_std_23)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE ${RAGE_GAME_DEFINITIONS})
    target_compile_options(${target} PRIVATE -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine)
    # The page, the pause and the message of the test win over those of the game.
    target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
    rw_warnings(${target})
    add_test(NAME observer_${name} COMMAND ${target})
    set_tests_properties(observer_${name} PROPERTIES TIMEOUT 10 LABELS unit)
endforeach()
target_link_libraries(test_observer_service PRIVATE motech_retroachievements)
target_include_directories(test_observer_service SYSTEM PRIVATE "${plugin}/tests" "${plugin}/src")
