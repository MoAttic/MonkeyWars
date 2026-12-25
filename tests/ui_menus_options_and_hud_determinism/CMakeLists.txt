# SPDX-License-Identifier: GPL-3.0-or-later
# Determinism of the menus, the options flows and the scene and HUD draws: every scenario runs in two fresh processes whose
# memory is filled with 0xA5 and 0x5A and must report bit identical digests. The runs need fork and a linker with --wrap.
if(NOT UNIX OR APPLE OR NOT TARGET rw_ui)
    return()
endif()

function(ui_det_program name)
    add_executable(test_ui_det_${name} test_${name}.c det.c ${ARGN})
    target_link_libraries(test_ui_det_${name} PRIVATE "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys>"
        Threads::Threads m)
    target_include_directories(test_ui_det_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
        "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/code/game/include" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_ui_det_${name} PRIVATE UI_ASSET_DIR="${PROJECT_SOURCE_DIR}/code/assets/ui")
    # Every allocation of the program starts as the fill byte of its run.
    target_link_options(test_ui_det_${name} PRIVATE -Wl,--wrap=malloc)
    rw_warnings(test_ui_det_${name})
    # fork and pipe under strict C23.
    set_source_files_properties(det.c PROPERTIES COMPILE_DEFINITIONS _POSIX_C_SOURCE=200809L)
endfunction()

function(ui_det_test name program)
    add_test(NAME ${name} COMMAND test_ui_det_${program} ${ARGN})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endfunction()

ui_det_program(focus)
ui_det_program(flows fixture.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
ui_det_program(emission fixture.c)

ui_det_test(ui_det_focus focus menu)
ui_det_test(ui_det_lifecycle focus lifecycle)
ui_det_test(ui_det_options flows options)
ui_det_test(ui_det_binding flows binding)
ui_det_test(ui_det_names flows names)
ui_det_test(ui_det_emission_sizes emission)
ui_det_test(ui_det_emission_20000x10984 emission 0)
ui_det_test(ui_det_emission_1337x777 emission 1)
ui_det_test(ui_det_emission_419x1999 emission 2)
ui_det_test(ui_det_emission_640x480 emission 3)
