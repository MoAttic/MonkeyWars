# SPDX-License-Identifier: GPL-3.0-or-later
# The slot, control and roster row modules of the pak interface screen on the 64 bit guest pointer path.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RagePakRowsTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(rows_dir "${root}/code/game/src/UI/TSMOS/SCREENS/PAKINTERFACESCREEN")
set(rows "${rows_dir}/PAKINTERFACE_RELABELSLOTROWS.c" "${rows_dir}/PAKINTERFACE_UPDATEPLAYERCONTROLROWS.c"
    "${rows_dir}/PAKINTERFACE_LABELACTIVEPROFILEROWS.c")
set_source_files_properties(${rows} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_pak_rows.c guest_words.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(target test_pak_rows)
add_executable(${target} test_pak_rows.c guest_words.c ${rows})
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/code" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME pak_rows COMMAND ${target})
set_tests_properties(pak_rows PROPERTIES LABELS unit)

# The name entry edits and the screen exit, on the same guest word arena.
set(name_edit_dir "${rows_dir}")
set(name_edit_sources "${name_edit_dir}/PAKINTERFACE_INCREMENTNAMECHARACTER.c"
    "${name_edit_dir}/PAKINTERFACE_DECREMENTNAMECHARACTER.c" "${name_edit_dir}/PAKINTERFACE_MOVENAMECURSORFORWARD.c"
    "${name_edit_dir}/PAKINTERFACE_BEGINSCREENEXIT.c")
set_source_files_properties(${name_edit_sources} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_pak_name_edit.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(name_edit_target test_pak_name_edit)
add_executable(${name_edit_target} test_pak_name_edit.c guest_words.c ${name_edit_sources})
target_include_directories(${name_edit_target} PRIVATE "${root}/shim" "${root}/code" "${root}/shim/boot")
target_compile_definitions(${name_edit_target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(${name_edit_target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${name_edit_target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${name_edit_target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${name_edit_target} PRIVATE -Wl,--gc-sections)
add_test(NAME pak_name_edit COMMAND ${name_edit_target})
set_tests_properties(pak_name_edit PROPERTIES LABELS unit)

# The linked profile modules, on the same guest word arena.
set(links_sources "${rows_dir}/PAKINTERFACE_JOINCHOSENPROFILE.c" "${rows_dir}/PAKINTERFACE_BUILDSAVEPACKET.c"
    "${rows_dir}/PAKINTERFACE_LOADLINKEDPLAYERPROFILE.c" "${rows_dir}/PAKINTERFACE_BEGINLINKEDPROFILETRANSFER.c"
    "${rows_dir}/PAKINTERFACE_LOADALLLINKEDPROFILES.c" "${rows_dir}/PAKINTERFACE_REASSIGNLOCALPROFILES.c")
set_source_files_properties(${links_sources} PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_pak_links.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(links_target test_pak_links)
add_executable(${links_target} test_pak_links.c guest_words.c ${links_sources})
target_include_directories(${links_target} PRIVATE "${root}/shim" "${root}/code" "${root}/shim/boot")
target_compile_definitions(${links_target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(${links_target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${links_target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${links_target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${links_target} PRIVATE -Wl,--gc-sections)
add_test(NAME pak_links COMMAND ${links_target})
set_tests_properties(pak_links PROPERTIES LABELS unit)
