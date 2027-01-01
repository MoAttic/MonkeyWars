# SPDX-License-Identifier: GPL-3.0-or-later
# Quickmatch's range checks stop with a name instead of clamping (PORT/QUICKMATCH.H).
if(NOT TARGET motech_core)
    return()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(target test_quickmatch_stops)
add_executable(${target} test_quickmatch.c "${root}/code/qcommon/com_note.c" "${root}/code/qcommon/com_rng.c" "${root}/code/client/cl_quick_match.c")
target_compile_features(${target} PRIVATE c_std_23)
target_include_directories(${target} PRIVATE "${root}/code/game/include" "${root}/code")
target_compile_definitions(${target} PRIVATE _POSIX_C_SOURCE=200809L)
target_link_libraries(${target} PRIVATE motech_core)
target_link_options(${target} PRIVATE "LINKER:--wrap=abort")
target_compile_options(${target} PRIVATE -Werror -UNDEBUG)
add_test(NAME quickmatch_stops COMMAND ${target})
set_tests_properties(quickmatch_stops PROPERTIES LABELS unit)
