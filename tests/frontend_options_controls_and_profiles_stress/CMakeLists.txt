# SPDX-License-Identifier: GPL-3.0-or-later
# Hostile saved bytes, numbers and strings against the bindings, control tuning, Controller Pak, join request, team setup
# and arena flyover units. No window and no device.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET rw_engine)
    return()
endif()
set(support "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
set(includes "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input" "${PROJECT_SOURCE_DIR}/code/input/tests"
    "${PROJECT_SOURCE_DIR}/tests")

foreach(name controls cards)
    set(target "test_fcps_${name}")
    add_executable(${target} "test_${name}.c" "${support}")
    target_link_libraries(${target} PRIVATE "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys>")
    target_include_directories(${target} PRIVATE ${includes})
    rw_warnings(${target})
    add_test(NAME fcps_${name} COMMAND ${target})
    set_tests_properties(fcps_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()

add_executable(test_fcps_game test_game.c "${support}")
target_include_directories(test_fcps_game PRIVATE ${includes})
rw_warnings(test_fcps_game)
target_compile_definitions(test_fcps_game PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_fcps_game PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_fcps_game PRIVATE rw_engine m)
# The test stands in for the controller lock, the pack sections and the game heap, so its calls win over the game's.
target_link_options(test_fcps_game PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME fcps_game COMMAND test_fcps_game)
set_tests_properties(fcps_game PROPERTIES LABELS unit TIMEOUT 10)
