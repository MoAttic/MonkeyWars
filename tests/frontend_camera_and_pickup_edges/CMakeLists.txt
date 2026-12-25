# SPDX-License-Identifier: GPL-3.0-or-later
# Edges of the camera, on screen, pickup, item menu and front end units of the real game library: odd viewports and frame
# rates, hostile cursors and indices, full menus and boundary timers.
if(NOT TARGET rw_engine)
    return()
endif()
foreach(name camera_and_onscrn_edges frontend_pickup_and_itemmenu_edges)
    set(target test_${name})
    add_executable(${target} ${target}.c)
    rw_warnings(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine)
    # Each test records the calls its units make, so its own definitions win over the game's.
    target_link_options(${target} PRIVATE -Wl,--allow-multiple-definition)
    if(UNIX)
        target_link_libraries(${target} PRIVATE m)
    endif()
    add_test(NAME ${name} COMMAND ${target})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
