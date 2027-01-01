# SPDX-License-Identifier: GPL-3.0-or-later
# The motions that step on each call move as far at 30, 60, 120 and 144 ticks a second, over the real game library. What
# surrounds a motion is wrapped at link time, and only GNU compatible ELF linkers can wrap a symbol.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT TARGET rw_engine)
    return()
endif()

set(target test_motion_rates)
add_executable(${target} ${target}.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine)
foreach(seam CCollision_SweepPoint Player_BuildPlayerViewTransform Player_GetPlayerViewTranslation
        Gobjinst_BuildActorAimQuaternion Playerai_GetRouteCursorPoint Playerai_GetRouteCursorNextPoint
        InstHdr_FindActorModelEntry Com_RngLocal motech_rng_range_u32)
    target_link_options(${target} PRIVATE "LINKER:--wrap=${seam}")
endforeach()
foreach(motion marker current_spin current_rise path_steer camera_height force_near ribbon_frame)
    add_test(NAME motion_rates_${motion} COMMAND ${target} ${motion})
    set_tests_properties(motion_rates_${motion} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
