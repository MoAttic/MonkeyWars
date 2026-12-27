# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the menu UI: the console view, the cursor and the console frame, then the select pages, the expansions page,
# the boot overlay and the button icons. Both run on the real UI slice with a recording renderer and memory fixtures.
if(NOT TARGET rw_ui)
    return()
endif()
foreach(name console_and_cursor select_and_boot)
    set(target ui_edges_${name})
    add_executable(${target} test_${name}_edges.c)
    target_compile_features(${target} PRIVATE c_std_23)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/ui"
                               "${PROJECT_SOURCE_DIR}/code/game/include" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE UI_ASSET_DIR="${PROJECT_SOURCE_DIR}/code/assets/ui")
    target_link_libraries(${target} PRIVATE motech_core motech_pack motech_ui motech_render motech_input
                          "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys>" Threads::Threads m)
    rw_warnings(${target})
    if(name STREQUAL "console_and_cursor")
        foreach(symbol SDL_CreateColorCursor SDL_SetCursor SDL_DestroyCursor SDL_GetDefaultCursor)
            target_link_options(${target} PRIVATE "LINKER:--wrap=${symbol}")
        endforeach()
    endif()
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
