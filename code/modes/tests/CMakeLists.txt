# SPDX-License-Identifier: GPL-3.0-or-later
# The modes of code/modes. test_<name>.c is one test named modes_test_<name> over rw_modes alone, which needs no engine.
# test_bridge.c also takes the real match start, team choice and player placement of the game, with the engine faked.
file(GLOB sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/test_*.c")
list(FILTER sources EXCLUDE REGEX "/test_bridge\\.c$")
list(SORT sources)
foreach(source IN LISTS sources)
    get_filename_component(name "${source}" NAME_WE)
    string(REGEX REPLACE "^test_" "" name "${name}")
    set(test "modes_test_${name}")
    add_executable(${test} "${source}")
    target_include_directories(${test} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(${test} PRIVATE rw_modes)
    rw_warnings(${test})
    add_test(NAME ${test} COMMAND ${test})
    set_tests_properties(${test} PROPERTIES TIMEOUT 10)
endforeach()

# The roles read the settings records of the game. -idirafter makes their older headers system headers.
target_compile_options(modes_test_roles PRIVATE -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_compile_definitions(modes_test_roles PRIVATE ${RAGE_GAME_DEFINITIONS})

target_sources(modes_test_modes PRIVATE "${PROJECT_SOURCE_DIR}/code/qcommon/com_matchspec.c")

set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set_source_files_properties("${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c" PROPERTIES INCLUDE_DIRECTORIES
    "${PROJECT_SOURCE_DIR}/code/game/include")
set(bridge_units "${game}/FRONTEND/STAGE/STAGE.c" "${game}/ENGINE/GAMEFLOW/AUTHORED_FRAME.c"
    "${game}/FRONTEND/RANDOM/RANDOM_REPLACETEXTOCCURRENCES.c"
    "${game}/FRONTEND/TEAM_ASSIGN/TEAM_ASSIGN.c" "${game}/DATA/NATIVE/audio.c"
    "${game}/OVLGAME/PLAYER/PLAYER_PLACEPLAYERFORROUND.c")
set_source_files_properties(${bridge_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(modes_test_bridge test_bridge.c "${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c"
    "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_arms.c" ${bridge_units})
target_include_directories(modes_test_bridge PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(modes_test_bridge PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(modes_test_bridge PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(modes_test_bridge PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(modes_test_bridge PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(modes_test_bridge PRIVATE -Wl,--gc-sections)
target_link_libraries(modes_test_bridge PRIVATE rw_modes)
add_test(NAME modes_test_bridge COMMAND modes_test_bridge)
set_tests_properties(modes_test_bridge PROPERTIES TIMEOUT 10)
