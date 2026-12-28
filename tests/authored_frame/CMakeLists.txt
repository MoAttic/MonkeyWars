# SPDX-License-Identifier: GPL-3.0-or-later
# The authored frame rule over the real Game_Tick, frame build and fades, built once with two ticks a built frame and
# once with one. The linker drops the functions of each unit that no check reaches.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(flow "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE/GAMEFLOW")
set(units "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE/GAMEFLOW.c" "${flow}/AUTHORED_FRAME.c"
    "${flow}/BUILDANDSUBMITSESSIONFRAME.c" "${flow}/UPDATEFADETRANSITION.c")
set_source_files_properties(${units} PROPERTIES COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
set(step_header "${PROJECT_SOURCE_DIR}/code/game/include/COMMON/FIXED_STEP.H")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${step_header}")
file(READ "${step_header}" step_text)

# A build of the test whose own copy of the step header gives a built frame this many ticks.
function(authored_frame_build target ticks)
    string(REGEX REPLACE "#define GAME_TICKS_PER_FRAME [0-9]+u" "#define GAME_TICKS_PER_FRAME ${ticks}u" text
        "${step_text}")
    set(generated "${CMAKE_CURRENT_BINARY_DIR}/ticks${ticks}")
    file(CONFIGURE OUTPUT "${generated}/COMMON/FIXED_STEP.H" CONTENT "${text}" @ONLY)
    add_executable(${target} test_authored_frame.c ${units})
    target_include_directories(${target} PRIVATE "${generated}" "${PROJECT_SOURCE_DIR}/code"
        "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C EXPECTED_TICKS=${ticks}u)
    target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    target_link_options(${target} PRIVATE -Wl,--gc-sections)
    target_link_libraries(${target} PRIVATE motech_core motech_render motech_pause m)
endfunction()

authored_frame_build(test_authored_frame 2)
authored_frame_build(test_authored_frame_one_tick 1)
add_dependencies(test_authored_frame test_authored_frame_one_tick)
add_test(NAME authored_frame COMMAND test_authored_frame "$<TARGET_FILE:test_authored_frame_one_tick>")
set_tests_properties(authored_frame PROPERTIES LABELS unit TIMEOUT 10)
