# SPDX-License-Identifier: GPL-3.0-or-later
# The host of the MoA scripts of packs: the MoA plugin of MoTech and the play modules of this game (code/assets/pack_moa.h).
# MoAttic/MoA is not public yet, so a build leaves the host out unless RAGE_MOA is ON. With ON, a source that cannot be read
# stops the configure. Include it after cmake/fighter.cmake.
option(RAGE_MOA "Build the host of the MoA scripts of packs, which needs the source of MoAttic/MoA" OFF)
if(NOT RAGE_MOA)
    message(STATUS "MoA scripts: left out, since MoAttic/MoA is not public yet. RAGE_MOA=ON builds them")
    return()
endif()

# Both sources come from the server that this checkout came from, so who may read this one there needs no other address.
set(rage_moa_server "https://github.com/MoAttic")
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${PROJECT_SOURCE_DIR}" remote
    OUTPUT_VARIABLE rage_remotes OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(rage_remotes)
    string(REGEX REPLACE "\n.*" "" rage_remote "${rage_remotes}")
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${PROJECT_SOURCE_DIR}" remote get-url "${rage_remote}"
        OUTPUT_VARIABLE rage_remote_url OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
    string(REGEX REPLACE "/[^/]+$" "" rage_moa_server "${rage_remote_url}")
endif()
set(ENV{GIT_TERMINAL_PROMPT} 0) # a refused clone fails and asks nothing

# Declared here first, with the pin of the plugin, so that the plugin takes the shared or offline source folder of rage_dep.
rage_dep(MoA "${rage_moa_server}/MoA.git" 9cb306b30e62ffad909d11bbf9f25415b88969ae
    EXCLUDE_FROM_ALL SYSTEM)
if(BUILD_TESTING)
    # The scripts that the tests run. Nothing else of that repository is built.
    rage_dep(MoAExampleMods "${rage_moa_server}/MoAExampleMods.git" 49ae1b9b61060f3b914d8eb4ce9cddb84fee0c2b
        SOURCE_SUBDIR fetch-only)
    set(CMAKE_DISABLE_PRECOMPILE_HEADERS ON)
    FetchContent_MakeAvailable(MoAExampleMods)
    unset(CMAKE_DISABLE_PRECOMPILE_HEADERS)
endif()
set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
add_subdirectory("${motech_SOURCE_DIR}/plugins/moa" "${CMAKE_BINARY_DIR}/_deps/motech_moa-build" EXCLUDE_FROM_ALL)
unset(CMAKE_COMPILE_WARNING_AS_ERROR)

# The one table that scripts are built against and the host is made with: the engine modules, then those of the game.
set(RAGE_MOA_TABLE "${CMAKE_BINARY_DIR}/moa/moa.capabilities.json")
set(rage_moa_modules)
foreach(module arms mechanism beacon)
    list(APPEND rage_moa_modules "${PROJECT_SOURCE_DIR}/code/assets/moa/${module}.json")
endforeach()
motech_moa_capabilities("${RAGE_MOA_TABLE}" ${rage_moa_modules})

# rage_moa_host(<target>): adds the host to a library or a test program.
function(rage_moa_host target)
    set(table_c "${CMAKE_CURRENT_BINARY_DIR}/${target}_moa_table.c")
    add_custom_command(OUTPUT "${table_c}"
        COMMAND "${RAGE_EMBED_BINARY}" --input "${RAGE_MOA_TABLE}" --output "${table_c}" --symbol pack_moa_table
        DEPENDS "${RAGE_MOA_TABLE}" "${RAGE_EMBED_BINARY}"
        COMMENT "Embedding the capability table of MoA"
        VERBATIM)
    target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code/assets/pack_moa.c" "${table_c}")
    target_link_libraries(${target} PUBLIC motech_moa)
endfunction()
