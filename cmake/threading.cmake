# SPDX-License-Identifier: GPL-3.0-or-later
# The engine's thread boundaries, one library each so a target links only the seams it runs:
#   rw_thread      code/sys/sys_thread.c and sys_jobs.c: the OS primitives and the bounded async worker pool
#   rw_framequeue  code/renderer/r_framequeue.c: immutable frame packets between the simulation and present
#   rw_sthread     code/audio/s_thread.c: the lock-free command ring and the OS audio thread
#   rw_simloop     code/qcommon/com_simloop.c and com_threads.c: the fixed tick coordinator and the thread layout
#   rw_imagecache  code/renderer/r_imagecache.c: async image decoding on the worker pool
# rage_threading_libraries(<sdl target>) defines them once. Both the native build and the game build call it after
# rw_common and rw_renderer exist.
include_guard(GLOBAL)

function(rage_threading_libraries sdl_target)
    if(TARGET rw_thread)
        return()
    endif()
    add_library(rw_thread STATIC
        "${PROJECT_SOURCE_DIR}/code/sys/sys_thread.c"
        "${PROJECT_SOURCE_DIR}/code/sys/sys_jobs.c")
    target_include_directories(rw_thread PUBLIC "${PROJECT_SOURCE_DIR}/code")
    target_link_libraries(rw_thread PRIVATE ${sdl_target})
    target_compile_features(rw_thread PUBLIC c_std_23)
    rw_warnings(rw_thread)

    add_library(rw_framequeue STATIC "${PROJECT_SOURCE_DIR}/code/renderer/r_framequeue.c")
    target_link_libraries(rw_framequeue PUBLIC rw_renderer rw_thread)
    rw_warnings(rw_framequeue)

    add_library(rw_sthread STATIC "${PROJECT_SOURCE_DIR}/code/audio/s_thread.c")
    target_link_libraries(rw_sthread PUBLIC rw_thread)
    rw_warnings(rw_sthread)

    add_library(rw_simloop STATIC "${PROJECT_SOURCE_DIR}/code/qcommon/com_simloop.c"
        "${PROJECT_SOURCE_DIR}/code/qcommon/com_threads.c")
    target_link_libraries(rw_simloop PUBLIC rw_common rw_framequeue)
    rw_warnings(rw_simloop)

    add_library(rw_imagecache STATIC "${PROJECT_SOURCE_DIR}/code/renderer/r_imagecache.c")
    target_link_libraries(rw_imagecache PUBLIC rw_thread)
    rw_warnings(rw_imagecache)
endfunction()
