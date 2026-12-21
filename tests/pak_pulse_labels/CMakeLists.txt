# SPDX-License-Identifier: GPL-3.0-or-later
# The idle panel label pulse of the pak interface screen on the 64 bit guest pointer path.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RagePakPulseLabelsTests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(pulse "${root}/code/game/src/UI/TSMOS/SCREENS/PAKINTERFACESCREEN/PAKINTERFACE_PULSEIDLEPANELLABELS.c")
set_source_files_properties("${pulse}" PROPERTIES
    INCLUDE_DIRECTORIES "${root}/code/game/include"
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
set_source_files_properties(test_pak_pulse_labels.c PROPERTIES
    COMPILE_OPTIONS "-include;${root}/shim/boot/native.h")
set(target test_pak_pulse_labels)
add_executable(${target} test_pak_pulse_labels.c "${pulse}")
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/code" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_libraries(${target} PRIVATE m)
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME pak_pulse_labels COMMAND ${target})
set_tests_properties(pak_pulse_labels PROPERTIES LABELS unit)
