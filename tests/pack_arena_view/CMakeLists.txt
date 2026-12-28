# SPDX-License-Identifier: GPL-3.0-or-later
# The draw of a pack arena for one view, over the real game library. The arena, the view and the draws are wrapped at link
# time, and only GNU compatible ELF linkers can wrap a symbol.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

set(target test_pack_arena_view)
add_executable(${target} ${target}.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine)
foreach(seam Level_InPlay Camera_ActiveViewState LevelDraw_View Geometry_BeginModelBatch Geometry_FlushModelBatch)
    target_link_options(${target} PRIVATE "LINKER:--wrap=${seam}")
endforeach()
add_test(NAME pack_arena_view COMMAND ${target})
set_tests_properties(pack_arena_view PROPERTIES LABELS unit TIMEOUT 10)
