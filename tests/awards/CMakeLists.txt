# SPDX-License-Identifier: GPL-3.0-or-later
# The awards end to end over the slice libraries. test_honors opens HONORS and its two pages through the real registry and game
# actions. test_match_awards finishes matches and reads the profile files they leave. Only the player, the Controller Pak and the disk
# are the test's own.
if(NOT TARGET rw_engine)
    return()
endif()
foreach(name IN ITEMS honors match_awards)
    set(target test_awards_${name})
    add_executable(${target} test_${name}.c)
    target_compile_features(${target} PRIVATE c_std_23)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE ${RAGE_GAME_DEFINITIONS})
    target_compile_options(${target} PRIVATE -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine)
    # The test's own player and match win over those of the game that the rest of the cartridge reaches.
    target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
    rw_warnings(${target})
    add_test(NAME awards_${name} COMMAND ${target})
    set_tests_properties(awards_${name} PROPERTIES TIMEOUT 10 LABELS unit)
endforeach()
# The test looks at the trees of the pages through what they register.
target_link_options(test_awards_honors PRIVATE "LINKER:--wrap=UI_ScreenRegister")
