# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageFramerateTests LANGUAGES C)
    enable_testing()
endif()
get_filename_component(framerate_root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(test_framerate test_framerate.c
    "${framerate_root}/code/sys/n64/framerate_settings.c"
    "${framerate_root}/code/qcommon/com_main.c"
    "${framerate_root}/code/qcommon/com_cmd.c"
    "${framerate_root}/code/qcommon/com_cvar.c")
if(RAGE_NATIVE_SETTINGS)
    target_compile_definitions(test_framerate PRIVATE RAGE_NATIVE_SETTINGS=1)
endif()
target_include_directories(test_framerate PRIVATE "${framerate_root}/code" "${framerate_root}/shim")
set_target_properties(test_framerate PROPERTIES C_STANDARD 23 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
if(MSVC)
    target_compile_options(test_framerate PRIVATE /W4 /WX)
else()
    target_compile_options(test_framerate PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()
add_test(NAME framerate COMMAND test_framerate)
set_tests_properties(framerate PROPERTIES LABELS unit)

if(NOT MSVC)
    set(framerate_hud_unit "${framerate_root}/code/game/src/ONSCRN/ONSCREEN_DRAWSCALEDMASKEDIMAGE.c")
    set_source_files_properties("${framerate_hud_unit}" PROPERTIES
        INCLUDE_DIRECTORIES "${framerate_root}/code/game/include"
        COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-w;-include;${framerate_root}/shim/boot/native.h")
    set_source_files_properties(test_framerate_hud.c PROPERTIES
        COMPILE_OPTIONS "-Wno-incompatible-pointer-types;-include;${framerate_root}/shim/boot/native.h")
    add_executable(test_framerate_hud test_framerate_hud.c "${framerate_hud_unit}")
    target_include_directories(test_framerate_hud PRIVATE "${framerate_root}/code" "${framerate_root}/shim" "${framerate_root}/shim/boot")
    target_compile_definitions(test_framerate_hud PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
    target_compile_options(test_framerate_hud PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
        -Werror -UNDEBUG -idirafter "${framerate_root}/code/game/include")
    if(RAGE_N64COMPAT_M32)
        target_compile_options(test_framerate_hud PRIVATE -m32)
        target_link_options(test_framerate_hud PRIVATE -m32)
    endif()
    if(RAGE_SANITIZERS)
        target_compile_options(test_framerate_hud PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(test_framerate_hud PRIVATE -fsanitize=address,undefined)
    endif()
    target_link_options(test_framerate_hud PRIVATE -Wl,--gc-sections)
    target_link_libraries(test_framerate_hud PRIVATE m)
    add_test(NAME framerate_hud COMMAND test_framerate_hud)
    set_tests_properties(framerate_hud PROPERTIES LABELS unit)
endif()
