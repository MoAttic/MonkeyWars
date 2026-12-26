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

# The late latch runs the game's own tick and render over a faked game step.
foreach(symbol Cache_LoadStart Cache_PumpLoads Game_Boot Game_Tick ItemMenu_RestoreBootMemory Hud_FrameIsOpen
        Hud_FramePublish G_MenuFrameTick R_FrameLatch)
    target_link_options(test_input_tick_late_latch PRIVATE "LINKER:--wrap=${symbol}")
endforeach()

foreach(module routing seats late_latch)
    add_test(NAME input_tick_${module} COMMAND test_input_tick_${module})
    set_tests_properties(input_tick_${module} PROPERTIES LABELS unit TIMEOUT 20)
endforeach()
# It plugs virtual pads into SDL's own gamepad subsystem.
set_tests_properties(input_tick_seats PROPERTIES LABELS slice)

# One test for each odd tick rate keeps every test short. Each runs all the odd sizes in freshly forked processes.
foreach(rate 37 60 144 984)
    add_test(NAME input_tick_determinism_${rate}hz COMMAND test_input_tick_determinism ${rate})
    set_tests_properties(input_tick_determinism_${rate}hz PROPERTIES LABELS unit TIMEOUT 30)
endforeach()
add_test(NAME input_tick_determinism_inputs COMMAND test_input_tick_determinism inputs)
set_tests_properties(input_tick_determinism_inputs PROPERTIES LABELS unit TIMEOUT 30)
