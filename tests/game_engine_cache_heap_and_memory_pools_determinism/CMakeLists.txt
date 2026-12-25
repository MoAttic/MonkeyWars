# SPDX-License-Identifier: GPL-3.0-or-later
# Determinism and restart tests of the game's memory units: the heap, the pack backed cache sections, the lists and the
# pools. Each program runs the real units over the test's own globals and records the calls that leave them.
set(engine "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE")
set(heap_unit "${engine}/CACHE/HEAP/HEAP.c")
set(sections_unit "${engine}/CACHE/CACHE/CACHE_SECTIONS.c")
set(pool_units "${engine}/LISTS/LISTS.c" "${engine}/SIMPPOOL/SIMPPOOL.c" "${engine}/RUMBLE/RUMBLE.c"
    "${engine}/CACHE/LIST/LIST.c")
set_source_files_properties(${heap_unit} ${sections_unit} ${pool_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")

add_executable(test_memory_heap test_heap.c ${heap_unit})
add_executable(test_memory_cache_sections test_cache_section_cycles.c ${sections_unit}
    "${PROJECT_SOURCE_DIR}/code/sys/sys_jobs.c" "${PROJECT_SOURCE_DIR}/code/sys/sys_thread.c")
add_executable(test_memory_pools test_lists_and_pools.c ${pool_units})

find_package(Threads REQUIRED)
# The section test walks its generated tree with nftw.
target_compile_definitions(test_memory_cache_sections PRIVATE _XOPEN_SOURCE=700)
target_link_libraries(test_memory_cache_sections PRIVATE motech_pack ${RAGE_SDL_TARGET} Threads::Threads)

foreach(name heap cache_sections pools)
    set(target test_memory_${name})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit. The functions a test does not call go with their sections.
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror=incompatible-pointer-types -UNDEBUG
        -fno-strict-aliasing -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    if(APPLE)
        target_link_options(${target} PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(${target} PRIVATE -Wl,--gc-sections)
    endif()
    if(UNIX)
        target_link_libraries(${target} PRIVATE m)
    endif()
    add_test(NAME memory_determinism_${name} COMMAND ${target})
    set_tests_properties(memory_determinism_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
