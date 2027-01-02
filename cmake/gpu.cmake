# SPDX-License-Identifier: GPL-3.0-or-later
# The GPU device of the game (code/sys/sys_gpu.h), one in each build: sdl is SDL_GPU over Vulkan or Direct3D 12, gles3 is
# OpenGL ES 3.0 and the only one of Android, gles2 is OpenGL ES 2.0 for the Tiny target, a VideoCore IV under Mesa's vc4, and
# soft draws on the processor with no graphics driver (code/soft), on Linux.
if(ANDROID)
    set(rage_gpu_platform gles3)
else()
    set(rage_gpu_platform sdl)
endif()
if(RAGE_GPU STREQUAL "")
    set(RAGE_GPU ${rage_gpu_platform})
endif()
if(NOT RAGE_GPU MATCHES "^(sdl|gles3|gles2|soft)$" OR (ANDROID AND NOT RAGE_GPU STREQUAL "gles3")
    OR (RAGE_GPU STREQUAL "soft" AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux"))
    message(FATAL_ERROR "RAGE_GPU ${RAGE_GPU} is no GPU device of ${CMAKE_SYSTEM_NAME}")
endif()
# The software picture. The device of a soft build, its picture test and the Tiny benchmark compile it.
set(RAGE_SOFT_SOURCES "${PROJECT_SOURCE_DIR}/code/soft/soft_image.c" "${PROJECT_SOURCE_DIR}/code/soft/soft_pool.c"
    "${PROJECT_SOURCE_DIR}/code/soft/soft_raster.c" "${PROJECT_SOURCE_DIR}/code/soft/soft_setup.c"
    "${PROJECT_SOURCE_DIR}/code/soft/soft_shade.c" "${PROJECT_SOURCE_DIR}/code/soft/soft_light.c"
    "${PROJECT_SOURCE_DIR}/code/soft/soft_shadow.c" "${PROJECT_SOURCE_DIR}/code/soft/soft_keep.c" "${PROJECT_SOURCE_DIR}/code/soft/soft_view.c"
    "${PROJECT_SOURCE_DIR}/code/sys/sys_gpu_plan.c")
# The variant for 512 bit registers (soft_lanes.h) works on a whole chunk at once. Without the width the compiler
# halves it. It may not join the loads of the lanes to a gather either, which is slower on many processors. The link would do that
# after all, so these files are ready before it.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    set_source_files_properties(${RAGE_SOFT_SOURCES} PROPERTIES COMPILE_OPTIONS "-mprefer-vector-width=512;-fno-slp-vectorize;-fno-lto")
endif()
if(RAGE_GPU STREQUAL "gles2")
    find_library(RAGE_GLESV2 GLESv2 REQUIRED)
endif()
