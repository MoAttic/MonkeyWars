# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the input subsystem: the keyboard, the mouse look, the press latch, the pad processing and the
# controller assignment. cmake/test_discovery.cmake adds this directory after the shim and labels the tests unit. They run
# against the compat library, so a build without it skips them.

# The client input units of the native build.
if(NOT RAGE_N64COMPAT_ONLY)
    foreach(module accessory_enable accessory_maintenance controller_mode controller_rollover controllers input replay snapshot)
        add_executable(in_test_${module} test_${module}.c)
        target_link_libraries(in_test_${module} PRIVATE rw_common rw_renderer rw_sound rw_input)
        target_include_directories(in_test_${module} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
        rw_warnings(in_test_${module})
        add_test(NAME in_test_${module} COMMAND in_test_${module})
    endforeach()
endif()

if(NOT TARGET n64compat)
    return()
endif()

# One pure C unit with its source, built with the 32 bit flags of the shim.
function(in_test name source)
    add_executable(in_test_${name} test_${name}.c ${source})
    target_include_directories(in_test_${name} PRIVATE "${N64C_SHIM_DIR}" "${PROJECT_SOURCE_DIR}/code")
    target_compile_options(in_test_${name} PRIVATE -Wall -Wextra -Werror)
    target_compile_features(in_test_${name} PRIVATE c_std_11)
    if(N64C_M32)
        target_compile_options(in_test_${name} PRIVATE -m32)
        target_link_options(in_test_${name} PRIVATE -m32)
    endif()
    add_test(NAME in_test_${name} COMMAND in_test_${name})
    set_tests_properties(in_test_${name} PROPERTIES TIMEOUT 10)
endfunction()

in_test(mouse ../in_mouse.c)
target_link_libraries(in_test_mouse PRIVATE m)
# Raw mouse look (GitHub 14): the late latch, the turn animation hysteresis and the pitch clamp. Pure C.
in_test(look_math ../in_look.c)
target_link_libraries(in_test_look_math PRIVATE Threads::Threads m)
# Keyboard walk latch and weapon wheel key state machines: pure C, no SDL.
in_test(keyboard ../in_keyboard.c)

if(NOT RAGE_DECOMP_COVERAGE)
    add_executable(in_test_press_latch test_press_latch.c)
    target_include_directories(in_test_press_latch PRIVATE "${N64C_SHIM_DIR}" "${PROJECT_SOURCE_DIR}/code")
    target_compile_options(in_test_press_latch PRIVATE -Wall -Wextra -Werror)
    if(N64C_M32 AND NOT ANDROID)
        target_compile_options(in_test_press_latch PRIVATE -m32 -msse2 -mfpmath=sse)
        target_link_options(in_test_press_latch PRIVATE -m32)
    endif()
    add_test(NAME in_test_press_latch COMMAND in_test_press_latch)
    set_tests_properties(in_test_press_latch PROPERTIES TIMEOUT 30)
endif()

foreach(t padproc assign)
    add_executable(in_test_${t} test_${t}.c)
    target_link_libraries(in_test_${t} PRIVATE n64compat)
    target_include_directories(in_test_${t} PRIVATE "${N64C_SHIM_DIR}" "${PROJECT_SOURCE_DIR}/code")
    target_compile_options(in_test_${t} PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID)
        # Guest threads run on stacks at a fixed address (os/os_posix_proc.c), so the image is not position independent.
        target_link_options(in_test_${t} PRIVATE -no-pie)
    endif()
    add_test(NAME in_test_${t} COMMAND in_test_${t})
endforeach()
