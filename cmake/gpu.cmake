# SPDX-License-Identifier: GPL-3.0-or-later
# The GPU device of the game (code/sys/sys_gpu.h), one in each build: sdl is SDL_GPU over Vulkan or Direct3D 12, gles3 is
# OpenGL ES 3.0 and the only one of Android, gles2 is OpenGL ES 2.0 for the Tiny target, a VideoCore IV under Mesa's vc4.
if(ANDROID)
    set(rage_gpu_platform gles3)
else()
    set(rage_gpu_platform sdl)
endif()
if(RAGE_GPU STREQUAL "")
    set(RAGE_GPU ${rage_gpu_platform})
endif()
if(NOT RAGE_GPU MATCHES "^(sdl|gles3|gles2)$" OR (ANDROID AND NOT RAGE_GPU STREQUAL "gles3"))
    message(FATAL_ERROR "RAGE_GPU ${RAGE_GPU} is no GPU device of ${CMAKE_SYSTEM_NAME}")
endif()
if(RAGE_GPU STREQUAL "gles2")
    find_library(RAGE_GLESV2 GLESv2 REQUIRED)
endif()
