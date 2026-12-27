# SPDX-License-Identifier: GPL-3.0-or-later
# The headless input to game tick pipeline: SDL events through the Input plugin, the MoTech engine pump, the game's own
# G_OnInput and the fixed tick loop. No window, device or pack is needed.
if(NOT TARGET rw_engine OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

set(input_tests "${PROJECT_SOURCE_DIR}/code/input/tests")
foreach(module routing seats determinism late_latch)
    set(target test_input_tick_${module})
    add_executable(${target} test_${module}.c pipeline.c "${input_tests}/in_test_support.c")
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/code/input"
        "${input_tests}" "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(${target} PRIVATE _POSIX_C_SOURCE=200809L)
    target_link_libraries(${target} PRIVATE rw_engine)
    rw_warnings(${target})
endforeach()

# The seats plug virtual pads into the fake pads.
include("${PROJECT_SOURCE_DIR}/tests/fake_pads.cmake")
rage_fake_pads(test_input_tick_seats)

# The late latch runs the game's own tick and render over a faked game step.
foreach(symbol Cache_LoadStart Cache_PumpLoads Game_Boot Game_Tick ItemMenu_RestoreBootMemory Hud_FrameIsOpen
        Hud_FramePublish G_MenuFrameTick G_PictureShown R_FrameLatch)
    target_link_options(test_input_tick_late_latch PRIVATE "LINKER:--wrap=${symbol}")
endforeach()

foreach(module routing seats late_latch)
    add_test(NAME input_tick_${module} COMMAND test_input_tick_${module})
    set_tests_properties(input_tick_${module} PROPERTIES LABELS unit TIMEOUT 20)
endforeach()

# One test for each odd tick rate keeps every test short, and one more varies the inputs. Every input runs under each
# poison byte in an entry of its own, and the test compares what they wrote. A run that is not listed here fails it. A
# run is <rate>-<size index>-<variant>-<poison>.
set(runs_inputs)
foreach(run 37-3-0 60-3-0 144-3-0 984-3-0 60-3-6)
    list(APPEND runs_inputs ${run}-165 ${run}-90)
endforeach()
set(cases inputs)
foreach(rate 37 60 144 984)
    list(APPEND cases ${rate}hz)
    set(runs_${rate}hz)
    foreach(size RANGE 3)
        list(APPEND runs_${rate}hz ${rate}-${size}-0-165 ${rate}-${size}-0-90)
    endforeach()
endforeach()
foreach(case IN LISTS cases)
    set(name input_tick_determinism_${case})
    set(folder "${CMAKE_CURRENT_BINARY_DIR}/${case}")
    file(MAKE_DIRECTORY "${folder}")
    foreach(run IN LISTS runs_${case})
        string(REPLACE "-" ";" words "${run}")
        add_test(NAME ${name}_${run} COMMAND test_input_tick_determinism run ${words} "${folder}")
        set_tests_properties(${name}_${run} PROPERTIES LABELS unit TIMEOUT 30 FIXTURES_SETUP ${name})
    endforeach()
    string(REPLACE "hz" "" argument "${case}")
    add_test(NAME ${name} COMMAND test_input_tick_determinism ${argument} "${folder}")
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 30 FIXTURES_REQUIRED ${name})
endforeach()
