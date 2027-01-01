# SPDX-License-Identifier: GPL-3.0-or-later
# MoAExampleMods, the library that makes packs from the ROMs of other games (moa_example_mods.h), and the host of the MoA
# scripts of packs: the MoA plugin of MoTech and the play modules of this game (code/assets/pack_moa.h). Include it after
# cmake/fighter.cmake.

# The sources come from the server that this checkout came from, so who may read this one there needs no other address.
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

# The public copy of MoAExampleMods has a history of its own, so the same files have another commit there. A new pin changes both.
# A fork on GitHub, a clone of a local folder and a source archive take the public copy.
if(rage_moa_server MATCHES "^(https?|ssh)://|^[^/]+@[^/]+:" AND NOT rage_moa_server MATCHES "github\\.com[:/]")
    rage_dep(MoAExampleMods "${rage_moa_server}/MoAExampleMods.git" 8bb3fdcd2ec6e9917978bea80a6e1931d22447aa
        EXCLUDE_FROM_ALL)
else()
    rage_dep(MoAExampleMods https://github.com/MoAttic/MoAExampleMods.git 6ee02998a875dec7cc1c7f74040fc4c3d4824701
        EXCLUDE_FROM_ALL)
endif()
# A pack holds characters alone.
set(MODINSTALLER_ITEMS OFF CACHE BOOL "" FORCE)
set(MODINSTALLER_MAPS OFF CACHE BOOL "" FORCE)
set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
set(CMAKE_DISABLE_PRECOMPILE_HEADERS ON)
FetchContent_MakeAvailable(MoAExampleMods)
unset(CMAKE_DISABLE_PRECOMPILE_HEADERS)
unset(CMAKE_COMPILE_WARNING_AS_ERROR)

# MoAttic/MoA is not public yet, so a build leaves the host out unless RAGE_MOA is ON. With ON, a source that cannot be read
# stops the configure.
option(RAGE_MOA "Build the host of the MoA scripts of packs, which needs the source of MoAttic/MoA" OFF)
if(NOT RAGE_MOA)
    message(STATUS "MoA scripts: left out, since MoAttic/MoA is not public yet. RAGE_MOA=ON builds them")
    return()
endif()

# Declared here first, with the pin of the plugin, so that the plugin takes the shared or offline source folder of rage_dep.
rage_dep(MoA "${rage_moa_server}/MoA.git" 9cb306b30e62ffad909d11bbf9f25415b88969ae
    EXCLUDE_FROM_ALL SYSTEM)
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
