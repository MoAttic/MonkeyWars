# SPDX-License-Identifier: GPL-3.0-or-later
# The gameflow timing, fade, scroll, backdrop and round start units over fakes of the calls they make. The linker drops the
# functions of those units that no check reaches.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(flow "${game}/ENGINE/GAMEFLOW")
set(flow_units "${flow}/AUTHORED_FRAME.c" "${flow}/BOOT_SEQUENCE.c" "${flow}/BUILDANDSUBMITSESSIONFRAME.c" "${flow}/CCREDITS_UPDATESCROLL.c"
    "${flow}/CONFIGUREVIDEOANDENTERMODEUS.c" "${flow}/DRAWCOLORRECTANGLE.c" "${flow}/DRAWFULLSCREENBACKDROP.c"
    "${flow}/DRAWINTROBACKDROP.c" "${flow}/DRAWMODE4BACKDROP.c"
    "${flow}/SETFRAMEDIRECTION.c" "${flow}/STARTROUND.c" "${flow}/STARTSESSIONTHREADS.c" "${flow}/UPDATEFADETRANSITION.c"
    "${flow}/UPDATEFRAMETIMING.c" "${game}/ENGINE/GRAPHU64/GRAPHU64_GETANGLEDISTANCE.c"
    "${game}/FRONTEND/PAUSE/PAUSE_STATE.c")
set_source_files_properties(${flow_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_engine_gameflow_timing_and_fade_fixes test_engine_gameflow_timing_and_fade_fixes.c ${flow_units}
    "${PROJECT_SOURCE_DIR}/tests/plain_match/no_boss.c")
target_include_directories(test_engine_gameflow_timing_and_fade_fixes PRIVATE "${PROJECT_SOURCE_DIR}/code"
    "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_engine_gameflow_timing_and_fade_fixes PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_engine_gameflow_timing_and_fade_fixes PRIVATE -fno-strict-aliasing -ffunction-sections
    -fdata-sections -UNDEBUG -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    # A finding fails the run, and a float that no integer can hold is one.
    set(flow_sanitizers -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all)
    target_compile_options(test_engine_gameflow_timing_and_fade_fixes PRIVATE ${flow_sanitizers} -fno-omit-frame-pointer)
    target_link_options(test_engine_gameflow_timing_and_fade_fixes PRIVATE ${flow_sanitizers})
endif()
target_link_options(test_engine_gameflow_timing_and_fade_fixes PRIVATE -Wl,--gc-sections)
target_link_libraries(test_engine_gameflow_timing_and_fade_fixes PRIVATE motech_core motech_render motech_pause m)
add_test(NAME engine_gameflow_timing_and_fade_fixes COMMAND test_engine_gameflow_timing_and_fade_fixes)
set_tests_properties(engine_gameflow_timing_and_fade_fixes PROPERTIES LABELS unit TIMEOUT 10)
