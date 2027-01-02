# SPDX-License-Identifier: GPL-3.0-or-later
# Startup and system error paths: the composition root, the frame loop and the prepack screen, with no display and no
# ROM. The failing platform calls are --wrap stubs, so this needs a GNU style linker.
if(NOT TARGET rw_engine OR NOT UNIX OR APPLE)
    return()
endif()

function(sys_edge_test name)
    cmake_parse_arguments(PARSE_ARGV 1 edge "" "" "WRAP;LINK")
    add_executable(${name} ${name}.c)
    rw_warnings(${name})
    target_include_directories(${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}"
        "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${name} PRIVATE _GNU_SOURCE)
    target_link_libraries(${name} PRIVATE ${edge_LINK} rw_engine rw_crash_deps ${RAGE_SDL_TARGET})
    foreach(symbol IN LISTS edge_WRAP)
        target_link_options(${name} PRIVATE "LINKER:--wrap=${symbol}")
    endforeach()
endfunction()

sys_edge_test(test_entry_edges LINK rage_install motech_retroachievements WRAP inst_rom_load inst_assets_extract_pk3 inst_assets_hud_font
    inst_assets_verify_pk3
    inst_assets_check Sys_TeeStderr Sys_LogNote Sys_PrepackNotice Sys_PrepackWaitPress Sys_FirstRunPromptRom Sys_VideoSetStartupTask Sys_FrameOpen
    Sys_VideoDrawLoadingBar Sys_VideoSetBootExtract Sys_VideoDrawExtract SDL_Delay SysLive_Reconcile
    Scene_LevelLoads R_ModelsMade Fighter_LooksMade Sys_GetRenderStats Sys_PlayClockLoaded
    moa_mods_scan moa_mods_install moa_mods_identify)
# The composition root is included ahead of the test unit, its main renamed, as the Android build renames it.
target_compile_definitions(test_entry_edges PRIVATE UI_BINDING_TAKE=1 main=Test_EntryMain)
target_compile_options(test_entry_edges PRIVATE
    "SHELL:-include \"${PROJECT_SOURCE_DIR}/code/sys/sys_game_entry.c\"")
# The game headers are older C than the strict test unit.
target_include_directories(test_entry_edges SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/code/game/include"
    "${PROJECT_SOURCE_DIR}/code/game")
foreach(group cli rom packs engine task steps scripts inbox steady mods integrity determinism smp)
    add_test(NAME sys_edges_entry_${group} COMMAND test_entry_edges ${group})
    set_tests_properties(sys_edges_entry_${group} PROPERTIES LABELS unit TIMEOUT 20)
endforeach()

sys_edge_test(test_entry_routes LINK rage_install motech_retroachievements WRAP inst_shimmy_game inst_setup_uninstall shimmy_crash_helper_main
    inst_shimmy_paths SDL_GetBasePath)
target_compile_definitions(test_entry_routes PRIVATE UI_BINDING_TAKE=1 main=Test_EntryMain)
target_compile_options(test_entry_routes PRIVATE
    "SHELL:-include \"${PROJECT_SOURCE_DIR}/code/sys/sys_game_entry.c\"")
target_include_directories(test_entry_routes SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/code/game/include"
    "${PROJECT_SOURCE_DIR}/code/game")
add_test(NAME sys_edges_entry_routes COMMAND test_entry_routes)
set_tests_properties(sys_edges_entry_routes PROPERTIES LABELS unit TIMEOUT 10)

sys_edge_test(test_frame_edges WRAP Sys_Init Sys_Shutdown Sys_GetDisplayInfo Sys_VideoSize Sys_SetRenderAspect Sys_ApplyDisplay
    Sys_VideoPaused Sys_SetPresentMode Sys_PollInput Sys_SleepUntil SDL_AddEventWatch)
add_test(NAME sys_edges_frame COMMAND test_frame_edges)

sys_edge_test(test_prepack_edges WRAP Sys_Window Sys_VideoSize Sys_GetDisplayInfo Sys_VideoPresentRgba
    SDL_InitSubSystem SDL_CreateWindow SDL_DestroyWindow SDL_CreateRenderer SDL_GetWindowSize
    SDL_GetWindowSizeInPixels)
add_test(NAME sys_edges_prepack COMMAND test_prepack_edges)

set_tests_properties(sys_edges_frame PROPERTIES LABELS unit TIMEOUT 20)
# It starts SDL's video on the dummy driver and draws the screen in software.
set_tests_properties(sys_edges_prepack PROPERTIES LABELS slice TIMEOUT 20)
