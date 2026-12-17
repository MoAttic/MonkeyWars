# SPDX-License-Identifier: GPL-3.0-or-later
# RWE owns this fork of the shim. Build its source directly; no sibling repository is fetched.
set(N64C_SHIM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/shim")
set(RAGE_PORT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/code/sys/n64")
if(RAGE_N64COMPAT_M32)
    set(N64C_M32 ON)
endif()
# The shim's boot tools read shim-bindings.txt from N64C_PORT_DIR.
set(rage_boot_env "N64C_PORT_DIR=${N64C_SHIM_DIR}/boot")
if(WIN32)
    # Windows/i386 (mingw-w64) prefixes C names with "_"; Windows/x86_64 has no prefix.
    # Both use COFF object/section rules (N64C_COFF=1) and the target's binutils.
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        list(APPEND rage_boot_env "N64C_SYMBOL_PREFIX=_")
    endif()
    list(APPEND rage_boot_env "N64C_COFF=1" "N64C_NM=${CMAKE_NM}" "N64C_CC=${CMAKE_C_COMPILER}")
elseif(ANDROID)
    list(APPEND rage_boot_env "N64C_NM=${CMAKE_NM}" "N64C_CC=${CMAKE_C_COMPILER}")
endif()

# The Linux fixture links the real sound backend against controlled SDL calls.
# Resolve the shim and SDL targets after the selected preset has created them.
function(rage_audio_device_test)
    if(NOT TARGET n64compat OR NOT TARGET SDL3::SDL3-static)
        return()
    endif()
    add_executable(n64c_test_audio_device "${N64C_SHIM_DIR}/tests/test_audio_device.c")
    target_include_directories(n64c_test_audio_device PRIVATE $<TARGET_PROPERTY:SDL3::SDL3-static,INTERFACE_INCLUDE_DIRECTORIES>)
    target_compile_options(n64c_test_audio_device PRIVATE -Wall -Wextra -Werror -UNDEBUG)
    target_link_options(n64c_test_audio_device PRIVATE -Wl,--wrap=pthread_cond_wait)
    target_link_libraries(n64c_test_audio_device PRIVATE n64compat)
    add_test(NAME n64c_audio_device COMMAND n64c_test_audio_device)
    set_tests_properties(n64c_audio_device PROPERTIES LABELS unit)
endfunction()
if(BUILD_TESTING AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING)
    cmake_language(DEFER CALL rage_audio_device_test)
endif()
