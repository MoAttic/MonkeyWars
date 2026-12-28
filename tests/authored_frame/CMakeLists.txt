# SPDX-License-Identifier: GPL-3.0-or-later
# The authored frame rule over the real Game_Tick, frame build and fades, at every tick rate. The linker drops the
# functions of each unit that no check reaches.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(flow "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE/GAMEFLOW")
set(units "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE/GAMEFLOW.c" "${flow}/AUTHORED_FRAME.c"
    "${flow}/BUILDANDSUBMITSESSIONFRAME.c" "${flow}/UPDATEFADETRANSITION.c")
set_source_files_properties(${units} PROPERTIES COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_authored_frame test_authored_frame.c ${units})
target_include_directories(test_authored_frame PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_authored_frame PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_authored_frame PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_authored_frame PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_authored_frame PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_authored_frame PRIVATE -Wl,--gc-sections)
target_link_libraries(test_authored_frame PRIVATE motech_core motech_render motech_pause m)
add_test(NAME authored_frame COMMAND test_authored_frame)
set_tests_properties(authored_frame PROPERTIES LABELS unit TIMEOUT 10)
