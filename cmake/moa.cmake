# SPDX-License-Identifier: GPL-3.0-or-later
# The host of the MoA scripts of packs: the MoA plugin of MoTech and the play modules of this game (code/assets/pack_moa.h).
# MoAttic/MoA is not public yet, so a build leaves the host out unless RAGE_MOA is ON. With ON, a source that cannot be read
# stops the configure. Include it after cmake/fighter.cmake.
option(RAGE_MOA "Build the host of the MoA scripts of packs, which needs the source of MoAttic/MoA" OFF)
set(RAGE_MOA_SCRIPTS "" CACHE PATH "Folder scripts of a MoAExampleMods checkout, whose packages the MoA tests run")
if(NOT RAGE_MOA)
    message(STATUS "MoA scripts: left out, since MoAttic/MoA is not public yet. RAGE_MOA=ON builds them")
    return()
endif()
if(BUILD_TESTING AND NOT EXISTS "${RAGE_MOA_SCRIPTS}/weapons/moa.json")
    message(FATAL_ERROR "The MoA tests need RAGE_MOA_SCRIPTS, the folder scripts of a MoAExampleMods checkout")
endif()

# Declared here first, with the pin of the plugin, so that the plugin takes the shared or offline source folder of rage_dep.
set(ENV{GIT_TERMINAL_PROMPT} 0) # a refused clone fails and asks nothing
rage_dep(MoA https://github.com/MoAttic/MoA.git 9cb306b30e62ffad909d11bbf9f25415b88969ae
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
