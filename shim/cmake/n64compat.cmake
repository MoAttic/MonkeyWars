# SPDX-License-Identifier: GPL-3.0-or-later
# Hand-written OS shim. Audio is the mixer (code/audio/mixer.cmake).
# Consumer contract: N64C_M32 (build -m32), an SDL3::SDL3-static target when the window/input/audio backends are wanted.
get_filename_component(N64C_SHIM_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
get_filename_component(N64C_CODE_DIR "${N64C_SHIM_DIR}/../code" ABSOLUTE)
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)
# os/ is the host seam: os_posix.c and os_win32.c each compile to nothing on the other OS (os/n64c_host.h).
file(GLOB n64compat_sources CONFIGURE_DEPENDS "${N64C_SHIM_DIR}/core/*.c" "${N64C_CODE_DIR}/renderer/r_math.c" "${PROJECT_SOURCE_DIR}/code/audio/*.c" "${PROJECT_SOURCE_DIR}/code/input/*.c" "${N64C_CODE_DIR}/ui/mwui_menu.c" "${N64C_CODE_DIR}/ui/mwui_theme.c" "${N64C_CODE_DIR}/ui/mwui_skin.c" "${N64C_CODE_DIR}/ui/mwui_transition.c" "${N64C_CODE_DIR}/ui/mwui_input.c" "${N64C_CODE_DIR}/ui/mwui_screen_*.c" "${PROJECT_SOURCE_DIR}/code/debug/*.c" "${N64C_SHIM_DIR}/os/*.c"
    "${PROJECT_SOURCE_DIR}/code/assets/*.c")
include("${N64C_CODE_DIR}/ui/ui_sources.cmake")
list(APPEND n64compat_sources ${MWUI_PORT_C})
if(TARGET rw_renderer)
    # The renderer's r_ units that need the shim headers: every unit under code/renderer that rw_renderer, rw_framequeue
    # and rw_imagecache do not build, and the ui_ interface seams of code/ui.
    file(GLOB n64compat_render_sources CONFIGURE_DEPENDS "${N64C_CODE_DIR}/renderer/r_*.c")
    get_target_property(n64compat_renderer_own rw_renderer SOURCES)
    list(TRANSFORM n64compat_renderer_own PREPEND "${PROJECT_SOURCE_DIR}/")
    list(REMOVE_ITEM n64compat_render_sources ${n64compat_renderer_own}
        "${N64C_CODE_DIR}/renderer/r_framequeue.c" "${N64C_CODE_DIR}/renderer/r_imagecache.c")
    if(CMAKE_CXX_COMPILER_LOADED)
        file(GLOB n64compat_render_cxx CONFIGURE_DEPENDS "${N64C_CODE_DIR}/renderer/r_*.cpp")
        list(APPEND n64compat_render_sources ${n64compat_render_cxx})
    endif()
    list(APPEND n64compat_sources ${n64compat_render_sources})
    foreach(name IN LISTS MWUI_RENDER_SEAMS_C)
        list(APPEND n64compat_sources "${N64C_CODE_DIR}/ui/${name}.c")
    endforeach()
endif()
# The debug flavour (dbg_public.h): RAGE_DEBUG_SWITCHES links the units that carry the test rig, and its absence links their
# empty stand-ins. No other unit changes with the flag.
set(n64c_debug_units "${PROJECT_SOURCE_DIR}/code/debug/dbg_boot" "${PROJECT_SOURCE_DIR}/code/debug/dbg_tas"
    "${PROJECT_SOURCE_DIR}/code/input/in_rig" "${N64C_SHIM_DIR}/os/os_crash_hang" "${N64C_SHIM_DIR}/os/os_fault_frame")
foreach(unit IN LISTS n64c_debug_units)
    if(RAGE_DEBUG_SWITCHES)
        list(REMOVE_ITEM n64compat_sources "${unit}_off.c")
    else()
        list(REMOVE_ITEM n64compat_sources "${unit}.c")
    endif()
endforeach()
# The mixer sources of code/audio are rw_mixer's (code/audio/mixer.cmake), never a second copy here.
list(FILTER n64compat_sources EXCLUDE REGEX "/code/audio/s_(adpcm|audio_[a-z]+|bank|compact|ctl|game_[a-z]+|handles|out[a-z_]*|players|release_assets|reverb|synth|tree)\\.c$")
# The controls store is rw_native_controls', and the game layer's debug boot is linked by the game target (cmake/decomp.cmake).
list(REMOVE_ITEM n64compat_sources "${PROJECT_SOURCE_DIR}/code/input/in_controls.c")
list(FILTER n64compat_sources EXCLUDE REGEX "/code/debug/dbg_host_boot(_off)?\\.c$")
# s_thread.c is rw_sthread's (cmake/threading.cmake), linked below, never a second copy here.
list(REMOVE_ITEM n64compat_sources "${PROJECT_SOURCE_DIR}/code/audio/s_thread.c")
if(NOT TARGET rw_simloop)
    list(REMOVE_ITEM n64compat_sources "${N64C_CODE_DIR}/renderer/r_smp.c")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/afile.cmake")
add_library(n64compat STATIC ${n64compat_sources})
if(RAGE_DEBUG_SWITCHES)
    set_property(SOURCE "${PROJECT_SOURCE_DIR}/code/debug/dbg_switches.c" APPEND
        PROPERTY COMPILE_DEFINITIONS RAGE_DEBUG_SWITCHES=1)
endif()
target_include_directories(n64compat PUBLIC "${N64C_SHIM_DIR}" "${N64C_CODE_DIR}")
target_link_libraries(n64compat PUBLIC rw_afile Threads::Threads m ${CMAKE_DL_LIBS})
if(TARGET rw_renderer)
    target_link_libraries(n64compat PUBLIC rw_renderer)
endif()
# The thread seams (cmake/threading.cmake): the audio thread is rw_sthread's, and the host's render thread
# (renderer/r_smp.c) and the boot's thread layout read the frame queue and Com_Threads. A shim configured without them
# leaves those units out.
if(TARGET rw_simloop)
    target_link_libraries(n64compat PUBLIC rw_sthread rw_simloop)
endif()
# The shim reads the controls store through in_controls.h: the port's rw_native_controls provides it, headers and
# symbols, so a consumer links the shim without the game build.
if(TARGET rw_native_controls)
    target_link_libraries(n64compat PRIVATE rw_native_controls)
endif()
if(TARGET SDL3::SDL3-static)
    target_link_libraries(n64compat PRIVATE SDL3::SDL3-static)
    target_compile_definitions(n64compat PRIVATE S_AUDIO_SDL3 IN_INPUT_SDL3)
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
