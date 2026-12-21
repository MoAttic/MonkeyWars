# SPDX-License-Identifier: GPL-3.0-or-later
# Standalone seam proof: cmake -S tests/binding_menu -B <build>; cmake --build <build>; ctest --test-dir <build>
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageBindingMenuTests LANGUAGES C)
    enable_testing()
endif()
get_filename_component(binding_root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
if(NOT TARGET SDL3::Headers)
    include(FetchContent)
    include("${binding_root}/cmake/deps.cmake")
    include("${binding_root}/cmake/sdl3.cmake")
endif()
set(binding_menu_sources test_binding_menu.c
    "${binding_root}/code/ui/binding_menu.c"
    "${binding_root}/code/client/in_bindings.c"
    "${binding_root}/code/qcommon/com_main.c"
    "${binding_root}/code/qcommon/com_cmd.c"
    "${binding_root}/code/qcommon/com_matchspec.c"
    "${binding_root}/code/qcommon/com_matchcmd.c"
    "${binding_root}/code/qcommon/com_award.c"
    "${binding_root}/code/qcommon/com_bindcmd.c"
    "${binding_root}/code/qcommon/com_cheatcmd.c"
    "${binding_root}/code/qcommon/com_cvarcmd.c"
    "${binding_root}/code/qcommon/com_settings.c"
    "${binding_root}/code/client/in_bindcmd.c"
    "${binding_root}/code/sys/n64/com_config_controls.c"
    "${binding_root}/code/qcommon/com_cvar.c"
    "${binding_root}/code/input/native_binds.c"
    "${binding_root}/code/input/native_input_config.c")
find_package(Threads REQUIRED)
add_executable(test_binding_menu ${binding_menu_sources}
    "${binding_root}/code/sys/n64/resolution_settings.c"
    "${binding_root}/code/sys/n64/framerate_settings.c"
    "${binding_root}/code/sys/n64/quick_match.c"
    "${binding_root}/code/sys/n64/debug_boot_off.c"
    "${binding_root}/code/sys/n64/runner/runner_off.c")
target_include_directories(test_binding_menu PRIVATE "${binding_root}" "${binding_root}/code" "${binding_root}/shim"
    "${binding_root}/shim/boot")
target_link_libraries(test_binding_menu PRIVATE SDL3::Headers Threads::Threads)
# game_entry.c reads the Shimmy descriptor, paths and crash types; this test stubs every Shimmy call.
target_include_directories(test_binding_menu PRIVATE $<TARGET_PROPERTY:shimmy,INTERFACE_INCLUDE_DIRECTORIES>)
target_compile_definitions(test_binding_menu PRIVATE NATIVE_INPUT_SDL3)
set_target_properties(test_binding_menu PROPERTIES C_STANDARD 23 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
if(MSVC)
    target_compile_options(test_binding_menu PRIVATE /W4 /WX)
else()
    target_compile_options(test_binding_menu PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME binding_menu COMMAND test_binding_menu)
set_tests_properties(binding_menu PROPERTIES LABELS unit)
add_executable(test_menu_archive ${binding_menu_sources})
target_include_directories(test_menu_archive PRIVATE "${binding_root}/code" "${binding_root}/shim")
target_link_libraries(test_menu_archive PRIVATE SDL3::Headers Threads::Threads)
target_compile_definitions(test_menu_archive PRIVATE NATIVE_INPUT_SDL3 MENU_ARCHIVE_TEST=1)
set_target_properties(test_menu_archive PROPERTIES C_STANDARD 23 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
if(MSVC)
    target_compile_options(test_menu_archive PRIVATE /W4 /WX)
else()
    target_compile_options(test_menu_archive PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME menu_archive COMMAND test_menu_archive)
set_tests_properties(menu_archive PROPERTIES LABELS unit)
