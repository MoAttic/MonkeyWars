# SPDX-License-Identifier: GPL-3.0-or-later
include("${CMAKE_CURRENT_LIST_DIR}/win.cmake")
# What every unit that reads the headers of the game is compiled with.
set(RAGE_GAME_DEFINITIONS NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The original game C is GNU C written against gcc's leniency: Clang 23 makes mismatched pointer and integer to pointer
# arguments an error. Tests that compile code/game sources take these, nothing wider. rw_game itself takes the safety
# profile and none of these.
set(RAGE_ORIGINAL_C_WARNING_FLAGS -Wno-error=incompatible-pointer-types -Wno-error=int-conversion
    -Wno-error=incompatible-function-pointer-types)
function(rw_warnings target)
    rage_win_compat(${target})
    set_target_properties(${target} PROPERTIES C_STANDARD 23 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wnull-dereference -Werror)
    endif()
endfunction()
