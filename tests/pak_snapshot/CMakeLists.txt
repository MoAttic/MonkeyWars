# SPDX-License-Identifier: GPL-3.0-or-later
# The Controller Pak snapshot menu modules on the 64 bit guest pointer path, over the guest word map of tests/pak_rows.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RagePakSnapshotTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(snapshot_dir "${root}/code/game/src/MENU/PAK/SNAPSHOT")
set(snapshot_sources "${snapshot_dir}/SNAPSHOT_EVALUATESAVECHANNEL.c")
set(guest_words "${root}/tests/pak_rows/guest_words.c")
set_source_files_properties(${snapshot_sources} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_pak_snapshot.c "${guest_words}" PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(target test_pak_snapshot)
add_executable(${target} test_pak_snapshot.c "${guest_words}" ${snapshot_sources})
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/code" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME pak_snapshot COMMAND ${target})
set_tests_properties(pak_snapshot PROPERTIES LABELS unit)

# The note browser close, on the same guest word map.
set(close_source "${snapshot_dir}/SNAPSHOT_CLOSENOTEBROWSER.c")
set_source_files_properties("${close_source}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_pak_close_browser.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(close_target test_pak_close_browser)
add_executable(${close_target} test_pak_close_browser.c "${guest_words}" "${close_source}")
target_include_directories(${close_target} PRIVATE "${root}/shim" "${root}/code" "${root}/shim/boot")
target_compile_definitions(${close_target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(${close_target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${close_target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${close_target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${close_target} PRIVATE -Wl,--gc-sections)
add_test(NAME pak_close_browser COMMAND ${close_target})
set_tests_properties(pak_close_browser PROPERTIES LABELS unit)

# The block load start and the two saves, over the real note byte order code.
set(save_source "${snapshot_dir}/SNAPSHOT_SAVECONTROLLERRECORD.c")
set_source_files_properties("${save_source}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_pak_save_record.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(save_target test_pak_save_record)
add_executable(${save_target} test_pak_save_record.c "${guest_words}" "${root}/code/input/in_pakfmt.c" "${save_source}")
target_include_directories(${save_target} PRIVATE "${root}/shim" "${root}/code" "${root}/shim/boot")
target_compile_definitions(${save_target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(${save_target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${save_target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${save_target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${save_target} PRIVATE -Wl,--gc-sections)
add_test(NAME pak_save_record COMMAND ${save_target})
set_tests_properties(pak_save_record PROPERTIES LABELS unit)
