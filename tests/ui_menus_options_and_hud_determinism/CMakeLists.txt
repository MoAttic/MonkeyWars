# SPDX-License-Identifier: GPL-3.0-or-later
# Determinism of the menus, the options flows and the scene and HUD draws: every scenario runs in two processes of its own whose
# memory is filled with 0xA5 and 0x5A and must report bit identical digests. The runs need a linker with --wrap.
if(NOT UNIX OR APPLE OR NOT TARGET rw_ui)
    return()
endif()

function(ui_det_program name)
    add_executable(test_ui_det_${name} test_${name}.c det.c ${ARGN})
    target_link_libraries(test_ui_det_${name} PRIVATE "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys>"
        Threads::Threads m)
    target_include_directories(test_ui_det_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
        "${PROJECT_SOURCE_DIR}/code/input/tests" "${PROJECT_SOURCE_DIR}/code/game/include" "${PROJECT_SOURCE_DIR}/tests")
    rage_reads_source_tree(test_ui_det_${name})
    # Every allocation of the program starts as the fill byte of its run.
    target_link_options(test_ui_det_${name} PRIVATE -Wl,--wrap=malloc)
    rw_warnings(test_ui_det_${name})
endfunction()

# Every run is one entry: each case of a part under each fill. The entry <name> compares what they wrote, and a case
# that is not listed here fails it. All entries of a test stand in one layer of cmake/test_layers.cmake.
function(ui_det_test name program part cases layer)
    set(folder "${CMAKE_CURRENT_BINARY_DIR}/${name}")
    file(MAKE_DIRECTORY "${folder}")
    math(EXPR last "${cases} - 1")
    foreach(case RANGE ${last})
        foreach(fill RANGE 1)
            set(run ${name}_${case}_${fill})
            add_test(NAME ${run} COMMAND test_ui_det_${program} run ${part} ${case} ${fill} "${folder}")
            set_tests_properties(${run} PROPERTIES LABELS "${layer}" TIMEOUT 10 FIXTURES_SETUP ${name})
        endforeach()
    endforeach()
    add_test(NAME ${name} COMMAND test_ui_det_${program} check ${part} "${folder}")
    set_tests_properties(${name} PROPERTIES LABELS "${layer}" TIMEOUT 10 FIXTURES_REQUIRED ${name})
endfunction()

ui_det_program(focus)
ui_det_program(flows fixture.c "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
ui_det_program(emission fixture.c)

ui_det_test(ui_det_focus focus menu 9 unit)
ui_det_test(ui_det_lifecycle focus lifecycle 8 unit)
ui_det_test(ui_det_options flows options 2 unit)
ui_det_test(ui_det_binding flows binding 2 unit)
ui_det_test(ui_det_names flows names 5 unit)
ui_det_test(ui_det_emission_sizes emission sizes 1 unit)
# The pages of a HUD, a menu and a pause at every rate, tick by tick.
foreach(size 20000x10984 1337x777 419x1999 640x480)
    ui_det_test(ui_det_emission_${size} emission ${size} 1 "slice;sanitize")
endforeach()
