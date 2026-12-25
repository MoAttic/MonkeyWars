# SPDX-License-Identifier: GPL-3.0-or-later
# Console, text layout, prompt and overlay units of code/ui and code/renderer: state tests and poisoned determinism runs.
# The determinism runs fork and wrap the allocator at link time, so the suite is a Linux one.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR ANDROID)
    return()
endif()

function(uco_run test program)
    add_test(NAME uco_${test} COMMAND uco_test_${program} ${ARGN})
    set_tests_properties(uco_${test} PROPERTIES TIMEOUT 10 LABELS "unit")
endfunction()

function(uco_program name)
    add_executable(uco_test_${name} test_${name}.c ${ARGN})
    target_include_directories(uco_test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/ui"
        "${PROJECT_SOURCE_DIR}/code/ui/tests" "${PROJECT_SOURCE_DIR}/code/game/include" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(uco_test_${name} PRIVATE UI_ASSET_DIR="${PROJECT_SOURCE_DIR}/code/assets/ui")
    rw_warnings(uco_test_${name})
endfunction()

# A program that is one test.
function(uco_test name)
    uco_program(${name} ${ARGN})
    uco_run(${name} ${name})
endfunction()

set(uco_ui_libs "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys>" Threads::Threads m)

uco_test(console_state)
target_link_libraries(uco_test_console_state PRIVATE ${uco_ui_libs})

uco_test(text_and_prompts "${PROJECT_SOURCE_DIR}/code/input/tests/in_test_support.c")
target_include_directories(uco_test_text_and_prompts PRIVATE "${PROJECT_SOURCE_DIR}/code/input"
    "${PROJECT_SOURCE_DIR}/code/input/tests")
# The prompt lines run on the in memory engine of the input tests, so the slices are named one by one.
target_link_libraries(uco_test_text_and_prompts PRIVATE
    "$<LINK_GROUP:RESCAN,rw_ui,rw_input,rw_assets,rw_sys,rw_renderer>" Threads::Threads m)

uco_test(ui_overlay_determinism uco_poison.c)
target_link_libraries(uco_test_ui_overlay_determinism PRIVATE ${uco_ui_libs})

uco_program(renderer_overlay_determinism uco_poison.c)
target_link_libraries(uco_test_renderer_overlay_determinism PRIVATE rw_engine)
# One test per surface size, each at every tick rate.
foreach(size 20000x10984 1337x777 419x1999 640x480)
    uco_run(renderer_overlay_determinism_${size} renderer_overlay_determinism ${size})
endforeach()

foreach(name ui_overlay_determinism renderer_overlay_determinism)
    target_compile_options(uco_test_${name} PRIVATE -fno-builtin-malloc -fno-builtin-realloc)
    target_link_options(uco_test_${name} PRIVATE -Wl,--wrap=malloc -Wl,--wrap=realloc)
endforeach()
