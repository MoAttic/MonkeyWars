# SPDX-License-Identifier: GPL-3.0-or-later
# Where a fighter comes back in a crowded match, over the real placement of the game library. The arena, its floor, its
# walls and the calls that leave a placement are wrapped at link time, and only GNU compatible ELF linkers can wrap a
# symbol.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

set(target test_spawn_spacing)
add_executable(${target} ${target}.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine)
foreach(seam Scene_FindPlacedObjectsByKey Scene_FindFloorPolygon Region_GetPolygonHeight CCollision_SweepPoint
        Player_ReleaseObjectHandles Control_SetProfileMode Player_InitActorHudState R_InterpGlobalCutOwner
        Fighter_Placed Player_EyeReset Portal_FindNearestPointIndex)
    target_link_options(${target} PRIVATE "LINKER:--wrap=${seam}")
endforeach()
add_test(NAME spawn_spacing COMMAND ${target})
set_tests_properties(spawn_spacing PROPERTIES LABELS unit TIMEOUT 10)
