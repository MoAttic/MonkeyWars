# SPDX-License-Identifier: GPL-3.0-or-later
# Tests of the port's own boot glue (code/sys/n64), built against the shim.
if(BUILD_TESTING AND TARGET n64compat AND NOT TARGET n64c_test_sched_glue)
    add_executable(n64c_test_sched_glue tests/test_sched_glue.c)
    target_include_directories(n64c_test_sched_glue PRIVATE code/sys/n64 "${N64C_SHIM_DIR}/boot")
    target_link_libraries(n64c_test_sched_glue PRIVATE n64compat)
    target_compile_options(n64c_test_sched_glue PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME n64c_sched_glue COMMAND n64c_test_sched_glue)
    set_tests_properties(n64c_sched_glue PROPERTIES TIMEOUT 10 LABELS "unit;install")
endif()
# The 9-Slice solver, pure C with nothing to link.
if(BUILD_TESTING AND NOT TARGET n64c_test_ninepatch)
    add_executable(n64c_test_ninepatch tests/test_ninepatch.c code/ui/ninepatch.c)
    target_include_directories(n64c_test_ninepatch PRIVATE code tests)
    target_link_libraries(n64c_test_ninepatch PRIVATE m)
    target_compile_options(n64c_test_ninepatch PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME n64c_ninepatch COMMAND n64c_test_ninepatch)
    set_tests_properties(n64c_ninepatch PROPERTIES TIMEOUT 10 LABELS "unit;install")
endif()
# The declarative menu framework and its shared theme table, pure C with nothing to link.
if(BUILD_TESTING AND NOT TARGET mwui_test_menu)
    add_executable(mwui_test_menu tests/test_mwui_menu.c code/ui/mwui_menu.c code/ui/mwui_theme.c code/ui/ninepatch.c)
    target_include_directories(mwui_test_menu PRIVATE code code/ui tests)
    target_link_libraries(mwui_test_menu PRIVATE m)
    target_compile_options(mwui_test_menu PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME mwui_menu COMMAND mwui_test_menu)
    set_tests_properties(mwui_menu PROPERTIES TIMEOUT 10 LABELS "unit;install")
endif()
# The input of the declarative menu (focus, accept, back, slider turns and the pointer), pure C with nothing to link.
if(BUILD_TESTING AND NOT TARGET mwui_test_input)
    add_executable(mwui_test_input tests/test_mwui_input.c code/ui/mwui_input.c code/ui/mwui_menu.c code/ui/mwui_theme.c
        code/ui/ninepatch.c)
    target_include_directories(mwui_test_input PRIVATE code code/ui tests)
    target_link_libraries(mwui_test_input PRIVATE m)
    target_compile_options(mwui_test_input PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME mwui_input COMMAND mwui_test_input)
    set_tests_properties(mwui_input PROPERTIES TIMEOUT 10 LABELS "unit;install")
endif()
# The menu lifecycle of the declarative menu (open, close, sweep and handoff), pure C with nothing to link.
if(BUILD_TESTING AND NOT TARGET mwui_test_transition)
    add_executable(mwui_test_transition tests/test_mwui_transition.c code/ui/mwui_transition.c)
    target_include_directories(mwui_test_transition PRIVATE code tests)
    target_link_libraries(mwui_test_transition PRIVATE m)
    target_compile_options(mwui_test_transition PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME mwui_transition COMMAND mwui_test_transition)
    set_tests_properties(mwui_transition PROPERTIES TIMEOUT 10 LABELS "unit;install")
endif()
# The Container layout of the menu consoles, pure C with nothing to link.
if(BUILD_TESTING AND NOT TARGET n64c_test_container)
    add_executable(n64c_test_container tests/test_container.c code/ui/container.c code/ui/ninepatch.c)
    target_include_directories(n64c_test_container PRIVATE code tests)
    target_link_libraries(n64c_test_container PRIVATE m)
    target_compile_options(n64c_test_container PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME n64c_container COMMAND n64c_test_container)
    set_tests_properties(n64c_container PROPERTIES TIMEOUT 10 LABELS "unit;install")
endif()
# The idle pose step of a menu 3D preview, header only.
if(BUILD_TESTING AND NOT TARGET n64c_test_preview_idle)
    add_executable(n64c_test_preview_idle tests/test_preview_idle.c)
    target_include_directories(n64c_test_preview_idle PRIVATE code tests)
    target_compile_options(n64c_test_preview_idle PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME n64c_preview_idle COMMAND n64c_test_preview_idle)
    set_tests_properties(n64c_preview_idle PROPERTIES TIMEOUT 10 LABELS "unit;install")
endif()
# When the Trial Catalog's bust and arena bay draw and are asked for, header only.
if(BUILD_TESTING AND NOT TARGET n64c_test_preview_ready)
    add_executable(n64c_test_preview_ready tests/test_preview_ready.c)
    target_include_directories(n64c_test_preview_ready PRIVATE code tests)
    target_compile_options(n64c_test_preview_ready PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME n64c_preview_ready COMMAND n64c_test_preview_ready)
    set_tests_properties(n64c_preview_ready PROPERTIES TIMEOUT 10 LABELS "unit;install")
endif()
# The lit frame of the floating menu box, header only.
if(BUILD_TESTING AND NOT TARGET n64c_test_panel_frame)
    add_executable(n64c_test_panel_frame tests/test_panel_frame.c)
    target_include_directories(n64c_test_panel_frame PRIVATE code tests)
    target_link_libraries(n64c_test_panel_frame PRIVATE m)
    target_compile_options(n64c_test_panel_frame PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME n64c_panel_frame COMMAND n64c_test_panel_frame)
    set_tests_properties(n64c_panel_frame PROPERTIES TIMEOUT 10 LABELS "unit;install")
endif()
# The world seal's runs and its rule on the CPU (code/sys/sys_world_seal.c), with no window or device.
if(BUILD_TESTING AND TARGET rw_renderer AND NOT TARGET n64c_test_world_seal)
    add_executable(n64c_test_world_seal tests/test_world_seal.c code/sys/sys_world_seal.c)
    target_include_directories(n64c_test_world_seal PRIVATE code code/sys tests)
    target_link_libraries(n64c_test_world_seal PRIVATE rw_renderer m)
    target_compile_options(n64c_test_world_seal PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME n64c_world_seal COMMAND n64c_test_world_seal)
    set_tests_properties(n64c_world_seal PROPERTIES TIMEOUT 10 LABELS "unit;install")
endif()
# The console shade math, pure C with nothing to link.
if(BUILD_TESTING AND NOT TARGET n64c_test_shade)
    add_executable(n64c_test_shade tests/test_shade.c code/ui/shade.c)
    target_include_directories(n64c_test_shade PRIVATE code tests)
    target_link_libraries(n64c_test_shade PRIVATE m)
    target_compile_options(n64c_test_shade PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME n64c_shade COMMAND n64c_test_shade)
    set_tests_properties(n64c_shade PROPERTIES TIMEOUT 10 LABELS "unit;install")
endif()
# The unified menu Container layout and procedural Rev 4 shader textures, pure C.
if(BUILD_TESTING AND NOT TARGET n64c_test_menu_layout)
    add_executable(n64c_test_menu_layout tests/test_menu_layout.c code/ui/ui_layout.c
        code/ui/container.c code/ui/ninepatch.c code/ui/shade.c)
    target_include_directories(n64c_test_menu_layout PRIVATE code tests)
    target_link_libraries(n64c_test_menu_layout PRIVATE m)
    target_compile_options(n64c_test_menu_layout PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME n64c_menu_layout COMMAND n64c_test_menu_layout)
    set_tests_properties(n64c_menu_layout PROPERTIES TIMEOUT 10 LABELS "unit;install")
endif()
# The native options pages against mocked game menu code and the real settings seam.
if(BUILD_TESTING AND TARGET n64compat AND NOT TARGET n64c_test_ui_options)
    add_executable(n64c_test_ui_options tests/test_ui_options.c code/ui/ui_options_video_adv.c
        code/ui/ui_options_sound.c)
    target_include_directories(n64c_test_ui_options PRIVATE code code/ui code/sys/n64 tests "${N64C_SHIM_DIR}" "${N64C_SHIM_DIR}/boot")
    target_link_libraries(n64c_test_ui_options PRIVATE n64compat)
    target_compile_options(n64c_test_ui_options PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME n64c_ui_options COMMAND n64c_test_ui_options)
    set_tests_properties(n64c_ui_options PROPERTIES TIMEOUT 10 LABELS "unit;install")
endif()
# Every Options row through the pages, the real settings host of game_entry.c and settings.json on the disk, on change
# and on Go Back, then read back by a fresh start (tests/settings_persistence).
if(BUILD_TESTING AND TARGET n64compat AND TARGET rw_com_config AND TARGET shimmy
   AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT TARGET test_settings_persistence)
    set(persist_dir "${PROJECT_SOURCE_DIR}/tests/settings_persistence")
    # The host and the pages both scenarios run on, compiled once. The scenario unit names the target.
    add_library(test_settings_host OBJECT "${persist_dir}/persist_host.c"
        "${persist_dir}/persist_pages.c" packaging/native/inst_paths.c code/ui/ui_options_video_adv.c
        code/ui/ui_options_sound.c code/ui/binding_menu.c code/client/in_bindings.c code/client/in_bindcmd.c
        code/client/cl_resolution.c code/client/cl_framerate.c code/client/cl_update_check.c
        code/client/cl_update_http.c code/client/cl_quick_match.c code/debug/dbg_host_boot_off.c
        code/sys/n64/runner/runner_off.c)
    foreach(target test_settings_host test_settings_persistence test_settings_relaunch)
        if(NOT TARGET ${target})
            string(REGEX REPLACE "^test_" "" scenario "${target}")
            add_executable(${target} "${persist_dir}/test_${scenario}.c")
            target_link_libraries(${target} PRIVATE test_settings_host)
            add_test(NAME ${scenario} COMMAND ${target} "${CMAKE_CURRENT_BINARY_DIR}/${scenario}-unit")
            set_tests_properties(${scenario} PROPERTIES TIMEOUT 120 LABELS unit)
            # A slow disk on demand: the writer thread's fsync waits while the test says so.
            target_link_options(${target} PRIVATE "LINKER:--wrap=fsync")
        endif()
        target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}" code code/ui code/sys/n64
            "${N64C_SHIM_DIR}" "${N64C_SHIM_DIR}/boot" $<TARGET_PROPERTY:shimmy,INTERFACE_INCLUDE_DIRECTORIES>)
        target_compile_definitions(${target} PRIVATE IN_INPUT_SDL3)
        target_link_libraries(${target} PRIVATE rw_com_config n64compat rw_cpu_budget SDL3::SDL3-static
            Threads::Threads)
        if(TARGET rw_n64_platform)
            target_link_libraries(${target} PRIVATE rw_n64_platform)
        else()
            target_link_libraries(${target} PRIVATE rw_platform)
        endif()
        # game_entry.c copies device names into the shim's shorter fields on purpose (it is built without -Werror).
        target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter
            -Wno-format-truncation)
    endforeach()
    # The Windows launcher on this host: the program starts itself again as a second process (test_settings_relaunch.c).
    target_link_options(test_settings_relaunch PRIVATE "LINKER:--wrap=n64c_host_process_start")
endif()

# Unit seams use real parsers and archives without creating a native window.
function(rage_settings_tests)
    if(TARGET test_quit)
        target_include_directories(test_quit PRIVATE "${N64C_SHIM_DIR}" "${PROJECT_SOURCE_DIR}/code" "${N64C_SHIM_DIR}/boot"
            "${PROJECT_SOURCE_DIR}/code/sys/n64")
        # This unit includes the entry for dispatch; discard its unused game main.
        if(NOT MSVC)
            target_compile_options(test_quit PRIVATE -ffunction-sections -fdata-sections)
            target_link_options(test_quit PRIVATE -Wl,--gc-sections)
        endif()
    endif()
    if(NOT BUILD_TESTING)
        return()
    endif()
    if(NOT TARGET test_framerate)
        add_subdirectory("${PROJECT_SOURCE_DIR}/tests/framerate" "${PROJECT_BINARY_DIR}/tests/framerate")
        add_executable(com_test_bindings "${PROJECT_SOURCE_DIR}/code/common/tests/test_bindings.c"
            "${PROJECT_SOURCE_DIR}/code/client/in_bindings.c" "${PROJECT_SOURCE_DIR}/code/input/in_binds.c"
            "${PROJECT_SOURCE_DIR}/code/input/in_config.c")
        target_compile_definitions(com_test_bindings PRIVATE IN_INPUT_SDL3)
        target_include_directories(com_test_bindings PRIVATE "${N64C_SHIM_DIR}" "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
        target_link_libraries(com_test_bindings PRIVATE rw_common SDL3::SDL3-static)
        rw_warnings(com_test_bindings)
        add_test(NAME com_test_bindings COMMAND com_test_bindings)
        set_tests_properties(com_test_bindings PROPERTIES LABELS unit)
        # A real schema version 2 store kept from before the controls version existed must play the same controls (code/common/tests/test_controls_store_v2.c).
        add_executable(com_test_controls_store_v2 "${PROJECT_SOURCE_DIR}/code/common/tests/test_controls_store_v2.c"
            "${PROJECT_SOURCE_DIR}/code/client/in_bindings.c" "${PROJECT_SOURCE_DIR}/code/input/in_binds.c"
            "${PROJECT_SOURCE_DIR}/code/input/in_config.c")
        target_compile_definitions(com_test_controls_store_v2 PRIVATE IN_INPUT_SDL3)
        target_include_directories(com_test_controls_store_v2 PRIVATE "${N64C_SHIM_DIR}" "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
        target_link_libraries(com_test_controls_store_v2 PRIVATE rw_common SDL3::SDL3-static)
        rw_warnings(com_test_controls_store_v2)
        set(store_golden "${PROJECT_SOURCE_DIR}/tests/fixtures/controls-store-v2.golden-native.txt")
        add_test(NAME com_test_controls_store_v2 COMMAND com_test_controls_store_v2
            "${PROJECT_SOURCE_DIR}/tests/fixtures/controls-store-v2-settings.json" "${store_golden}")
        set_tests_properties(com_test_controls_store_v2 PROPERTIES LABELS unit)
        target_sources(com_test_bindings PRIVATE
            "${PROJECT_SOURCE_DIR}/code/client/cl_resolution.c"
            "${PROJECT_SOURCE_DIR}/code/client/cl_framerate.c"
            "${PROJECT_SOURCE_DIR}/code/client/cl_update_check.c"
            "${PROJECT_SOURCE_DIR}/code/client/cl_update_http.c")
        if(WIN32)
            target_link_libraries(com_test_bindings PRIVATE ws2_32)
        endif()
        target_include_directories(com_test_bindings PRIVATE "${N64C_SHIM_DIR}/boot")
        target_compile_definitions(com_test_bindings PRIVATE
            RAGE_ENHANCED_DEFAULTS="${PROJECT_SOURCE_DIR}/packaging/linux/default.cfg")
    endif()
    if(NOT TARGET com_test_quick_match)
        add_executable(com_test_quick_match "${PROJECT_SOURCE_DIR}/code/common/tests/test_quick_match.c"
            "${PROJECT_SOURCE_DIR}/code/client/cl_quick_match.c")
        target_include_directories(com_test_quick_match PRIVATE "${PROJECT_SOURCE_DIR}/tests" "${PROJECT_SOURCE_DIR}/code"
            "${PROJECT_SOURCE_DIR}/code/sys/n64")
        target_link_libraries(com_test_quick_match PRIVATE rw_common)
        rw_warnings(com_test_quick_match)
        add_test(NAME com_test_quick_match COMMAND com_test_quick_match)
        set_tests_properties(com_test_quick_match PROPERTIES LABELS unit TIMEOUT 10)
    endif()
    if(NOT WIN32 AND NOT TARGET com_test_debug_boot)
        # The debug flavour's game layer start (debug_boot.c) with fakes of the two functions it sets and the switch reader.
        add_executable(com_test_debug_boot "${PROJECT_SOURCE_DIR}/code/common/tests/test_debug_boot.c"
            "${PROJECT_SOURCE_DIR}/code/debug/dbg_host_boot.c" "${PROJECT_SOURCE_DIR}/code/debug/dbg_switches.c")
        target_compile_definitions(com_test_debug_boot PRIVATE RAGE_DEBUG_SWITCHES=1)
        target_include_directories(com_test_debug_boot PRIVATE "${PROJECT_SOURCE_DIR}/tests" "${PROJECT_SOURCE_DIR}/code"
            "${PROJECT_SOURCE_DIR}/code/sys/n64" "${N64C_SHIM_DIR}")
        rw_warnings(com_test_debug_boot)
        add_test(NAME com_test_debug_boot COMMAND com_test_debug_boot)
        set_tests_properties(com_test_debug_boot PROPERTIES LABELS unit TIMEOUT 10)
    endif()
    # Match the rig's unit-options target and test name conventions.
    foreach(test IN ITEMS framerate binding_menu)
        if(TARGET test_${test} AND NOT TARGET n64c_test_${test})
            add_custom_target(n64c_test_${test} DEPENDS test_${test})
            add_test(NAME n64c_${test} COMMAND test_${test})
            set_tests_properties(n64c_${test} PROPERTIES LABELS unit)
        endif()
    endforeach()
endfunction()

if(BUILD_TESTING AND TARGET n64compat AND NOT TARGET test_model_bindings)
    add_executable(test_model_bindings tests/test_model_bindings.c)
    target_include_directories(test_model_bindings PRIVATE "${N64C_SHIM_DIR}" "${PROJECT_SOURCE_DIR}/code")
    target_link_libraries(test_model_bindings PRIVATE n64compat)
    add_test(NAME model_bindings COMMAND sh
        "${PROJECT_SOURCE_DIR}/tools/test_model_bindings.sh"
        --driver $<TARGET_FILE:test_model_bindings>
        --builder "${RAGE_IMAGE_SELECT}"
        --work "${CMAKE_CURRENT_BINARY_DIR}/model-binding-test")
    set_tests_properties(model_bindings PROPERTIES LABELS unit)
endif()
