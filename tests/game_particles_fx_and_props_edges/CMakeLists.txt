# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases and hostile inputs of the effect world, the particle pool, the simple instances and the placed props.
set(edge_tests fx_edges particle_edges instance_edges model_variant)
foreach(name ${edge_tests})
    add_executable(test_${name} test_${name}.c)
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(test_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(test_${name} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(test_${name} PRIVATE -fsanitize=address,undefined)
    endif()
    add_test(NAME game_particles_fx_and_props_edges_${name} COMMAND test_${name})
    set_tests_properties(game_particles_fx_and_props_edges_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# The first three run the real game library.
foreach(name fx_edges particle_edges instance_edges)
    target_link_libraries(test_${name} PRIVATE rw_engine)
endforeach()
# The last runs one real unit over a recorded cache. The unit's other functions are dropped with their sections.
set(variant_unit "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE/INSTANCE/SIMPINST/BARREL_SPAWNACTOREFFECT_DATA.c")
set_source_files_properties(${variant_unit} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
target_sources(test_model_variant PRIVATE ${variant_unit}
    "${PROJECT_SOURCE_DIR}/tests/plain_match/plain_pickups.c")
target_compile_options(test_model_variant PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections)
target_link_libraries(test_model_variant PRIVATE motech_pack)
if(APPLE)
    target_link_options(test_model_variant PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_model_variant PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_model_variant PRIVATE m)
endif()
