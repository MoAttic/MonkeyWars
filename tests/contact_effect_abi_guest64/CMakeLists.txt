# SPDX-License-Identifier: GPL-3.0-or-later
# Contact effect callbacks in g_effectCallbackFlags are invoked through ContactEffectHandler with
# (void *object, void *source, s32 effect, CVector3 position, ContactEffectStyle style). On 64-bit
# x86_64 SysV ABI, CVector3 passes in XMM registers and ContactEffectStyle in RCX. Handlers that
# declared Triple, Blast, or s32 stack words read the wrong registers and dropped effects.
cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(RageContactEffectAbiGuest64Tests LANGUAGES C)
    enable_testing()
endif()

get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(deliver "${root}/code/game/src/ENGINE/EVENTS/EVENTS_DELIVERCONTACTEFFECT.c")
set(apply_dmg "${root}/code/game/src/ENGINE/EVENTS/EVENTS_APPLYDAMAGEEVENT.c")
set(inc_nearby "${root}/code/game/src/ENGINE/EVENTS/EVENTS_INCREMENTNEARBYPLAYERCOUNTER.c")
set(post_msg "${root}/code/game/src/ENGINE/EVENTS/EVENTS_POSTGAMEPLAYMESSAGE.c")
set(play_clip "${root}/code/game/src/ENGINE/EVENTS/EVENTS_PLAYTEAMCLIP.c")

foreach(f IN LISTS deliver apply_dmg inc_nearby post_msg play_clip)
    set_source_files_properties("${f}" PROPERTIES
        INCLUDE_DIRECTORIES "${root}/code/game/include"
        COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")
endforeach()
set_source_files_properties(test_contact_effect_abi_guest64.c PROPERTIES
    COMPILE_OPTIONS "-std=gnu89;-Wno-incompatible-pointer-types;-Wno-int-conversion;-include;${root}/shim/boot/native.h")

set(target test_contact_effect_abi_guest64)
add_executable(${target}
    test_contact_effect_abi_guest64.c
    "${deliver}"
    "${apply_dmg}"
    "${inc_nearby}"
    "${post_msg}"
    "${play_clip}")
target_include_directories(${target} PRIVATE "${root}/shim" "${root}/shim/boot")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2 RAGE_NATIVE_SETTINGS=1)
target_compile_options(${target} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections
    -Werror -UNDEBUG -idirafter "${root}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(${target} PRIVATE -Wl,--gc-sections)
add_test(NAME contact_effect_abi_guest64 COMMAND ${target})
set_tests_properties(contact_effect_abi_guest64 PROPERTIES LABELS unit)
