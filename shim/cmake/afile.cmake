# SPDX-License-Identifier: GPL-3.0-or-later
# The background file writer (shim/afile): the Controller Pak and the native settings and profile files are saved by one
# writer thread, so no disk or share wait reaches the game or window thread. The shim and the native settings both
# link it, and it is declared once.
if(NOT TARGET rw_afile)
    set(THREADS_PREFER_PTHREAD_FLAG ON)
    find_package(Threads REQUIRED)
    get_filename_component(RAGE_AFILE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../code/afile" ABSOLUTE)
    add_library(rw_afile STATIC "${RAGE_AFILE_DIR}/native_afile.c")
    target_include_directories(rw_afile PUBLIC "${RAGE_AFILE_DIR}")
    target_link_libraries(rw_afile PUBLIC Threads::Threads)
    target_compile_features(rw_afile PRIVATE c_std_11)
    target_compile_options(rw_afile PRIVATE -Wall -Wextra -Werror)
    # The same 32-bit build as the shim, so the one library serves both.
    if(N64C_M32 AND NOT ANDROID)
        target_compile_options(rw_afile PUBLIC -m32 -msse2 -mfpmath=sse)
        target_link_options(rw_afile PUBLIC -m32)
    elseif(N64C_M32 AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86|i[3-6]86)")
        target_compile_options(rw_afile PUBLIC -msse2 -mfpmath=sse)
    endif()
endif()
