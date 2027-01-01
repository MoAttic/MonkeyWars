# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the pause bay actions. The real units run and every unit they call is faked.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(target test_frontend_pause_key_and_ammo_fixes)
add_executable(${target} test_frontend_pause_key_and_ammo_fixes.c "${PROJECT_SOURCE_DIR}/tests/plain_match/no_run.c"
    "${game}/FRONTEND/PAUSE/PAUSE_ACTION.c"
    "${game}/FRONTEND/PAUSE/PAUSE_STATE.c"
    "${PROJECT_SOURCE_DIR}/code/ui/menu_transition.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_frame.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_steel.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/console_strap.c"
    "${PROJECT_SOURCE_DIR}/code/ui/screens/steel_tile.c"
    "${PROJECT_SOURCE_DIR}/code/ui/weapon_icon.c"
    "${PROJECT_SOURCE_DIR}/tests/pack_arms/no_icons.c")
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(${target} PRIVATE -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all
        -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_libraries(${target} PRIVATE motech_core motech_pause)
rw_warnings(${target})
add_test(NAME frontend_pause_key_and_ammo_fixes COMMAND ${target})
set_tests_properties(frontend_pause_key_and_ammo_fixes PROPERTIES LABELS unit TIMEOUT 10)
