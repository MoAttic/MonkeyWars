# SPDX-License-Identifier: GPL-3.0-or-later
# Hand-written gfx/OS shim; audio links the vendored core (audio_abi/SOURCES.md).
# Consumer contract: N64C_M32 (build -m32), an SDL3::SDL3-static target when the window/input/audio backends are wanted.
get_filename_component(N64C_SHIM_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
get_filename_component(N64C_CODE_DIR "${N64C_SHIM_DIR}/../code" ABSOLUTE)
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)
# os/ is the host seam: os_posix.c and os_win32.c each compile to nothing on the other OS (os/n64c_host.h).
file(GLOB n64compat_sources CONFIGURE_DEPENDS "${N64C_SHIM_DIR}/core/*.c" "${N64C_SHIM_DIR}/audio/*.c" "${N64C_SHIM_DIR}/input/*.c" "${N64C_SHIM_DIR}/gfx/*.c" "${N64C_CODE_DIR}/ui/n64c_*.c" "${N64C_SHIM_DIR}/debug/*.c" "${N64C_SHIM_DIR}/os/*.c"
    "${N64C_SHIM_DIR}/assets/*.c")
if(TARGET rw_renderer)
    file(GLOB n64compat_render_sources CONFIGURE_DEPENDS "${N64C_SHIM_DIR}/render/*.c")
    list(APPEND n64compat_sources ${n64compat_render_sources})
endif()
list(REMOVE_ITEM n64compat_sources "${N64C_SHIM_DIR}/input/n64c_look.c" "${N64C_SHIM_DIR}/gfx/n64c_lights.c"
    "${N64C_SHIM_DIR}/gfx/n64c_particle_lights.c" "${N64C_SHIM_DIR}/gfx/n64c_lava_lights.c"
    "${N64C_SHIM_DIR}/input/n64c_mouse.c")
# The input adapter and the options screen are a shared core and one unit per edition (n64c_input_edition.h and
# n64c_menu_edition.h): exactly one edition unit of each joins the build, and the core knows no edition.
list(REMOVE_ITEM n64compat_sources "${N64C_SHIM_DIR}/input/n64c_input_native.c" "${N64C_SHIM_DIR}/input/n64c_input_oracle.c"
    "${N64C_CODE_DIR}/ui/n64c_menu_native.c" "${N64C_CODE_DIR}/ui/n64c_menu_oracle.c")
if(RAGE_NO_SDK_AUDIO)
    list(REMOVE_ITEM n64compat_sources "${N64C_SHIM_DIR}/audio/n64c_audio.c")
endif()
# The debug flavour (n64c_debug.h): RAGE_DEBUG_SWITCHES links the units that carry the test rig, and its absence links their
# empty stand-ins. No other unit changes with the flag.
set(n64c_debug_units debug/n64c_debug_boot debug/n64c_tas gfx/n64c_dltrace input/n64c_input_rig audio/n64c_audio_tap os/os_crash_hang os/os_fault_frame)
foreach(unit IN LISTS n64c_debug_units)
    if(RAGE_DEBUG_SWITCHES)
        list(REMOVE_ITEM n64compat_sources "${N64C_SHIM_DIR}/${unit}_off.c")
    else()
        list(REMOVE_ITEM n64compat_sources "${N64C_SHIM_DIR}/${unit}.c")
    endif()
endforeach()
include("${CMAKE_CURRENT_LIST_DIR}/afile.cmake")
if(RAGE_NATIVE_SETTINGS)
    list(APPEND n64compat_sources "${N64C_SHIM_DIR}/input/n64c_input_native.c" "${N64C_CODE_DIR}/ui/n64c_menu_native.c")
else()
    list(APPEND n64compat_sources "${N64C_SHIM_DIR}/input/n64c_input_oracle.c" "${N64C_CODE_DIR}/ui/n64c_menu_oracle.c")
endif()
add_library(n64compat STATIC ${n64compat_sources})
if(RAGE_DEBUG_SWITCHES)
    set_property(SOURCE "${N64C_SHIM_DIR}/debug/n64c_debug_switches.c" APPEND
        PROPERTY COMPILE_DEFINITIONS RAGE_DEBUG_SWITCHES=1)
endif()
target_include_directories(n64compat PUBLIC "${N64C_SHIM_DIR}" "${N64C_CODE_DIR}")
target_link_libraries(n64compat PUBLIC rw_afile Threads::Threads m ${CMAKE_DL_LIBS})
if(TARGET rw_renderer)
    target_link_libraries(n64compat PUBLIC rw_renderer)
endif()
if(RAGE_NO_SDK_AUDIO)
    target_compile_definitions(n64compat PRIVATE RAGE_NO_SDK_AUDIO=1)
else()
    target_link_libraries(n64compat PUBLIC n64compat_audio)
endif()
if(RAGE_NATIVE_SETTINGS)
    target_sources(n64compat PRIVATE "${N64C_SHIM_DIR}/input/n64c_look.c" "${N64C_SHIM_DIR}/gfx/n64c_lights.c"
        "${N64C_SHIM_DIR}/gfx/n64c_particle_lights.c" "${N64C_SHIM_DIR}/gfx/n64c_lava_lights.c"
        "${N64C_SHIM_DIR}/input/n64c_mouse.c")
    # The options structs cross the seam between the shim, the game and its tests.
    target_compile_definitions(n64compat PUBLIC RAGE_NATIVE_SETTINGS=1)
    # The shim reads the controls store through native_controls.h: the port's rw_native_controls provides it, headers and
    # symbols, so a consumer links the shim without the game build.
    if(TARGET rw_native_controls)
        target_link_libraries(n64compat PRIVATE rw_native_controls)
    endif()
endif()
if(TARGET SDL3::SDL3-static)
    target_link_libraries(n64compat PRIVATE SDL3::SDL3-static)
    target_compile_definitions(n64compat PRIVATE N64C_AUDIO_SDL3 N64C_INPUT_SDL3)
endif()
target_compile_features(n64compat PRIVATE c_std_11)
# The shim is built 32-bit so structure sizes and pointer width match the original; 64-bit follows later.
if(N64C_M32 AND NOT ANDROID) # an Android 32-bit ABI is 32-bit already (no -m32)
    target_compile_options(n64compat PUBLIC -m32 -msse2 -mfpmath=sse)
    target_link_options(n64compat PUBLIC -m32)
elseif(N64C_M32 AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86|i[3-6]86)")
    target_compile_options(n64compat PUBLIC -msse2 -mfpmath=sse)
endif()
target_compile_options(n64compat PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
if(BUILD_TESTING)
    add_subdirectory("${N64C_SHIM_DIR}/tests" n64c-tests)
endif()
