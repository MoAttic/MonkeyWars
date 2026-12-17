# SPDX-License-Identifier: GPL-3.0-or-later
# Windows (mingw-w64) support for the shared sources: POSIX names mapped onto Win32 (code/sys/win32), applied to
# every rage target by rw_warnings. Does nothing on other hosts.
if(WIN32 AND NOT MSVC)
    set(rage_win_dir "${CMAKE_CURRENT_LIST_DIR}/../code/sys/win32")
    add_library(rage_win STATIC "${rage_win_dir}/win_posix.c")
    target_include_directories(rage_win PRIVATE "${rage_win_dir}/compat")
    function(rage_win_compat target)
        target_include_directories(${target} BEFORE PRIVATE "${rage_win_dir}/compat")
        target_compile_definitions(${target} PRIVATE _POSIX_C_SOURCE=200809L)
        target_link_libraries(${target} PUBLIC rage_win)
    endfunction()
else()
    function(rage_win_compat target)
    endfunction()
endif()
