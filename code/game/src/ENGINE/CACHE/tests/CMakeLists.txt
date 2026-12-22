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
target_include_directories(test_cache_sections PRIVATE "${root}/code" "${root}/code/game/include")
target_compile_definitions(test_cache_sections PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_features(test_cache_sections PRIVATE c_std_23)
target_link_libraries(test_cache_sections PRIVATE motech_pack ${RAGE_SDL_TARGET} Threads::Threads)
add_test(NAME test_cache_sections COMMAND test_cache_sections)
set_tests_properties(test_cache_sections PROPERTIES TIMEOUT 20)
