# SPDX-License-Identifier: GPL-3.0-or-later
# The broadphase of a sweep against the exact test of every triangle, over the real collision units of the game library.
if(NOT TARGET rw_engine)
    return()
endif()

function(add_sweep_test name)
    set(target test_${name})
    add_executable(${target} ${target}.c)
    rw_warnings(${target})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(${target} PRIVATE rw_engine)
    if(UNIX)
        target_link_libraries(${target} PRIVATE m)
    endif()
    add_test(NAME ${name} COMMAND ${target})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endfunction()
add_sweep_test(collision_broadphase)

# A crowd on the way of one sweep. The pack around it is wrapped at link time, and only GNU compatible ELF linkers can wrap a symbol.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_sweep_test(collision_crowd)
    foreach(seam Geometry_ModelBlockKey Geometry_ModelSolid GetPackSection Barrel_GetImpactSlot Cache_RequestResource
            InstHdr_UsesDefaultDefinitionHandling)
        target_link_options(test_collision_crowd PRIVATE "LINKER:--wrap=${seam}")
    endforeach()
endif()
