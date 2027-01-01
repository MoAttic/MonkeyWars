# SPDX-License-Identifier: GPL-3.0-or-later
# Unit test of the pack backed section layer of the resource cache. The cache sections unit is built with fake
# Pack_LevelOpen, job pool and fatal seams, over the real virtual file system on a generated tree.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageCacheSectionTests LANGUAGES C)
    enable_testing()
endif()

find_package(Threads REQUIRED)

get_filename_component(root "../../../../../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(sections_unit "${root}/code/game/src/ENGINE/CACHE/CACHE/CACHE_SECTIONS.c")
set_source_files_properties("${sections_unit}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-w")
add_executable(test_cache_sections test_cache_sections.c "${sections_unit}" "${root}/code/sys/sys_jobs.c"
    "${root}/code/sys/sys_thread.c")
# The test unit makes its tree with mkdtemp, which strict C hides without the feature macro.
set_source_files_properties(test_cache_sections.c PROPERTIES COMPILE_DEFINITIONS "_POSIX_C_SOURCE=200809L")
target_include_directories(test_cache_sections PRIVATE "${root}/code" "${root}/code/game/include")
target_compile_definitions(test_cache_sections PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_features(test_cache_sections PRIVATE c_std_23)
target_link_libraries(test_cache_sections PRIVATE motech_pack ${RAGE_SDL_TARGET} Threads::Threads)
add_test(NAME test_cache_sections COMMAND test_cache_sections)
set_tests_properties(test_cache_sections PROPERTIES TIMEOUT 20)

# The request lists and the cache records run in the real cache, list, hash table and heap units over the real globals of
# runtime.c.
set(cache "${root}/code/game/src/ENGINE/CACHE")
set(cache_units "${cache}/CACHE/CACHE.c" "${cache}/CACHE/CACHE_ACQUIRELOADREQUESTWITHEVICTION.c"
    "${cache}/CACHE/CACHE_ALLOCATEHEAPWITHEVICTION.c" "${cache}/CACHE/CACHE_ALLOCATERESOURCEAT.c"
    "${cache}/CACHE/CACHE_ALLOCRESOURCEBLOCK.c" "${cache}/CACHE/CACHE_DRAWMEMORYUSAGE.c"
    "${cache}/CACHE/CACHE_INITIALIZERESOURCECACHE.c" "${cache}/CACHE/CACHE_LOADJOB.c"
    "${cache}/CACHE/CACHE_REQUESTPAIREDRESOURCE.c" "${cache}/CACHE/CACHE_RUNCOMPACTIONPASSES.c"
    "${cache}/HASHTABLE/HASHTABLE.c" "${cache}/HEAP/HEAP.c" "${cache}/LIST/LIST.c"
    "${root}/code/game/src/DATA/NATIVE/runtime.c")
set_source_files_properties(${cache_units} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
foreach(name cache_lists cache_records)
    add_executable(test_${name} test_${name}.c ${cache_units})
    target_include_directories(test_${name} PRIVATE "${root}/code" "${root}/tests")
    target_compile_definitions(test_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    target_compile_features(test_${name} PRIVATE c_std_23)
    # The game headers are older C than the test's own unit. The functions the test does not call go with their sections.
    target_compile_options(test_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -ffunction-sections -fdata-sections -idirafter "${root}/code/game/include")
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
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()

# A particle's texture is a pair, which the real locate unit writes over a faked texture directory.
set(locate_unit "${root}/code/game/src/ENGINE/TEXTLOAD/TEXTLOAD_LOCATETEXTURERESOURCE.c")
set_source_files_properties("${locate_unit}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_particle_texture test_particle_texture.c "${locate_unit}")
target_include_directories(test_particle_texture PRIVATE "${root}/code" "${root}/tests")
target_compile_definitions(test_particle_texture PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_features(test_particle_texture PRIVATE c_std_23)
target_compile_options(test_particle_texture PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${root}/code/game/include")
target_link_libraries(test_particle_texture PRIVATE motech_core motech_render)
if(NOT APPLE)
    target_link_options(test_particle_texture PRIVATE -Wl,--gc-sections)
endif()
add_test(NAME particle_texture COMMAND test_particle_texture)
set_tests_properties(particle_texture PROPERTIES LABELS unit TIMEOUT 10)
