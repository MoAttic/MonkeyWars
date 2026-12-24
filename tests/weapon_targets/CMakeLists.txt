# SPDX-License-Identifier: GPL-3.0-or-later
# What a weapon aims at, how far its projectile reaches and how its effect ends.
foreach(name aim_candidates particle_reach particle_finish)
    add_executable(test_${name} test_${name}.c)
    rw_warnings(test_${name})
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(test_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# The first two run the real game library over the real world record.
target_link_libraries(test_aim_candidates PRIVATE rw_engine)
target_link_libraries(test_particle_reach PRIVATE rw_engine)
# The last runs one real unit and records the calls it makes. The unit's other functions are dropped with their sections.
target_sources(test_particle_finish PRIVATE
    "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE/PARTICLE/PARTICLE_SPAWNCHILDEFFECT.c")
target_compile_options(test_particle_finish PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections)
if(APPLE)
    target_link_options(test_particle_finish PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_particle_finish PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_particle_finish PRIVATE m)
endif()
