# SPDX-License-Identifier: GPL-3.0-or-later
# Verifies that Control_CommitControllerInputs and Control_CommitProfileInput execute cleanly
# on x86_64 when g_controllerProfiles is at an 8-mod-16 address (matching N64 RDRAM 0x8010F328)
# and when Control_CommitProfileInput receives heap or stack pointers at any 4-byte offset mod 16.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageControlCommitUnaligned64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(control_src "${root}/code/game/src/ENGINE/CONTROL/CONTROL.c")
set_source_files_properties("${control_src}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-O3;-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_control_commit_unaligned64.c PROPERTIES
    COMPILE_OPTIONS "-std=gnu89;-Werror;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")

set(target test_control_commit_unaligned64)
add_executable(${target} test_control_commit_unaligned64.c "${control_src}")
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -fwrapv -ffunction-sections -fdata-sections
    -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME control_commit_unaligned64 COMMAND ${target})
set_tests_properties(control_commit_unaligned64 PROPERTIES LABELS unit)
