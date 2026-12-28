# SPDX-License-Identifier: GPL-3.0-or-later
# Edge cases of the engine heap, key table, lists and cache, and of the pad, rumble, trigger, matrix pool and material
# helpers. The real units run over the real globals; only what lies outside them is faked by the tests.
if(NOT TARGET motech_core)
    return()
endif()

set(engine "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE")
set(data "${PROJECT_SOURCE_DIR}/code/game/src/DATA/NATIVE")
set(cache "${engine}/CACHE")
set(heap_units "${cache}/CACHE/CACHE.c" "${cache}/CACHE/CACHE_ACQUIRELOADREQUESTWITHEVICTION.c"
    "${cache}/CACHE/CACHE_ALLOCATEHEAPWITHEVICTION.c" "${cache}/CACHE/CACHE_ALLOCATERESOURCEAT.c"
    "${cache}/CACHE/CACHE_ALLOCRESOURCEBLOCK.c" "${cache}/CACHE/CACHE_DRAWMEMORYUSAGE.c"
    "${cache}/CACHE/CACHE_INITIALIZERESOURCECACHE.c" "${cache}/CACHE/CACHE_LOADJOB.c"
    "${cache}/CACHE/CACHE_REQUESTPAIREDRESOURCE.c" "${cache}/CACHE/CACHE_RUNCOMPACTIONPASSES.c"
    "${cache}/HASHTABLE/HASHTABLE.c" "${cache}/HEAP/HEAP.c" "${cache}/LIST/LIST.c" "${data}/runtime.c")
set(control_units "${engine}/CONTROL/CONTROL.c" "${engine}/CONTROL/CONTROL_CYCLEACTORSNAPSHOTMODE.c"
    "${engine}/CONTPAD/CONTPAD.c" "${engine}/RUMBLE/RUMBLE.c" "${engine}/MAP/MAP.c" "${engine}/MATTABLE/MATTABLE.c"
    "${engine}/LINK/LINK.c" "${engine}/LINK/LINK_DISPATCHMATCHINGTRIGGERS.c"
    "${engine}/TENGINE/TENGINE_QUERYARTSENDOVERRIDE.c" "${cache}/LIST/LIST.c" "${data}/runtime.c" "${data}/state.c"
    "${data}/constants.c" "${data}/gameplay_constants.c" "${data}/game_values.c"
    "${data}/events.c" "${PROJECT_SOURCE_DIR}/code/qcommon/com_rng.c")
set_source_files_properties(${heap_units} ${control_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")

add_executable(test_engine_cache_heap_and_hash_edges test_engine_cache_heap_and_hash_edges.c ${heap_units})
add_executable(test_engine_control_rumble_and_link_edges test_engine_control_rumble_and_link_edges.c ${control_units})

foreach(name engine_cache_heap_and_hash_edges engine_control_rumble_and_link_edges)
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    target_compile_features(test_${name} PRIVATE c_std_23)
    # The game headers are older C than the test's own unit. The functions a test does not call go with their sections.
    target_compile_options(test_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    target_link_libraries(test_${name} PRIVATE motech_core motech_render)
    if(RAGE_SANITIZERS)
        target_compile_options(test_${name} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(test_${name} PRIVATE -fsanitize=address,undefined)
    endif()
    if(APPLE)
        target_link_options(test_${name} PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(test_${name} PRIVATE -Wl,--gc-sections)
    endif()
    if(UNIX)
        target_link_libraries(test_${name} PRIVATE m)
    endif()
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# The control unit commits the pads through the tick input of the engine.
target_link_libraries(test_engine_control_rumble_and_link_edges PRIVATE motech_input)
