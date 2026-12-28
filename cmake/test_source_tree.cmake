# SPDX-License-Identifier: GPL-3.0-or-later
# A test that reads the source tree at run time calls Test_SourcePath (tests/source_tree.h). Only the small generated unit
# names the worktree, so every unit of a test compiles the same in each one and hits the shared compiler cache.
include_guard(GLOBAL)

# rage_reads_source_tree(<target>...): gives each program Test_SourcePath. The objects join the sources and not the linked
# libraries, so the compile commands of the program stay as they were and cmake/shared_units still shares its units.
function(rage_reads_source_tree)
    if(NOT TARGET rage_source_tree)
        cmake_path(GET CMAKE_CURRENT_FUNCTION_LIST_DIR PARENT_PATH root)
        file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/source_tree_root.c"
            CONTENT "const char Test_SourceRoot[] = \"@root@\";\n" @ONLY)
        add_library(rage_source_tree OBJECT "${root}/tests/source_tree.c" "${CMAKE_BINARY_DIR}/source_tree_root.c")
    endif()
    foreach(target IN LISTS ARGN)
        target_sources(${target} PRIVATE "$<TARGET_OBJECTS:rage_source_tree>")
    endforeach()
endfunction()
