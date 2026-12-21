# SPDX-License-Identifier: GPL-3.0-or-later
# Shim tests live beside the shim: N64 names are allowed here and nowhere else outside the shim and the port's boundary directory.
# First load address of the 32-bit style image. A port sets RAGE_IMAGE_BASE_LINK_FLAG for its linker (lld has no
# -Ttext-segment). The standalone shim build links with GNU ld.
if(NOT RAGE_IMAGE_BASE_LINK_FLAG)
    set(RAGE_IMAGE_BASE_LINK_FLAG -Wl,-Ttext-segment=0x08048000)
endif()
foreach(t sched scsched interrupts si_timing clock gu pi_cont si_pfs cpak cpak_share pakfmt vi_dp rnc memory memory_win kseg_win memory64 guest_stack guest_stack_word guest_layout pi_relocate pi_resources pi_packed pi_cinema_track pi_anim_event pi_event_slots system fpu fpu_thread fpu_native fpcr host_fpu alctl reach fov_projection physics_sacred guest_wait int_pair sys_task)
    add_executable(n64c_test_${t} test_${t}.c)
    target_link_libraries(n64c_test_${t} PRIVATE n64compat)
    target_compile_options(n64c_test_${t} PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID)
        # Guest threads run on stacks at a fixed address (os/os_posix_proc.c). The game links its image at a fixed address
        # (cmake/decomp.cmake), so a test does too: a randomized i386 image can land on the stack range.
        target_link_options(n64c_test_${t} PRIVATE -no-pie)
    endif()
    add_test(NAME n64c_${t} COMMAND n64c_test_${t})
    set_tests_properties(n64c_${t} PROPERTIES LABELS unit)
endforeach()
# The physics test reads the cartridge's movement sources: it needs the repository root.
target_compile_definitions(n64c_test_physics_sacred PRIVATE RAGE_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86|i[3-6]86|x86_64|AMD64)$")
    add_library(n64c_test_fpu_soft_traps_nav OBJECT
        fpu_soft_traps_nav.c
        ../../code/game/src/AI/NAV/PLAYERSTATE/PLAYERSTATE.c)
    target_link_libraries(n64c_test_fpu_soft_traps_nav PRIVATE n64compat)
    target_include_directories(n64c_test_fpu_soft_traps_nav PRIVATE .. ../../code ../boot)
    target_compile_definitions(n64c_test_fpu_soft_traps_nav PRIVATE VERSION_US_REV1 NON_MATCHING _LANGUAGE_C F3DEX_GBI_2)
    target_compile_options(n64c_test_fpu_soft_traps_nav PRIVATE -O2 -fno-strict-aliasing -fwrapv
        -Wno-incompatible-pointer-types -Wno-int-conversion -Wno-implicit-function-declaration
        -Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers
        -iquote "${CMAKE_CURRENT_SOURCE_DIR}/../../code/game/include"
        -include "${CMAKE_CURRENT_SOURCE_DIR}/../boot/native.h")
    add_executable(n64c_test_fpu_soft_traps
        test_fpu_soft_traps.c
        ../core/boot_system.c
        $<TARGET_OBJECTS:n64c_test_fpu_soft_traps_nav>)
    target_compile_definitions(n64c_test_fpu_soft_traps PRIVATE N64C_FPU_SOFT_TRAPS=1)
    target_link_libraries(n64c_test_fpu_soft_traps PRIVATE n64compat)
    target_compile_options(n64c_test_fpu_soft_traps PRIVATE -O2 -Wall -Wextra -Werror -Wno-unused-parameter)
    target_link_options(n64c_test_fpu_soft_traps PRIVATE -no-pie)
    add_test(NAME n64c_fpu_soft_traps COMMAND n64c_test_fpu_soft_traps)
    set_tests_properties(n64c_fpu_soft_traps PROPERTIES LABELS unit)
endif()
add_executable(n64c_test_afile test_afile.c)
target_link_libraries(n64c_test_afile PRIVATE rw_afile)
target_compile_options(n64c_test_afile PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
add_test(NAME native_afile COMMAND n64c_test_afile)
set_tests_properties(native_afile PROPERTIES LABELS unit)
if(TARGET rw_renderer)
    add_executable(n64c_test_button_icons test_button_icons.c)
    target_link_libraries(n64c_test_button_icons PRIVATE n64compat)
    target_compile_options(n64c_test_button_icons PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME n64c_button_icons COMMAND n64c_test_button_icons)
    set_tests_properties(n64c_button_icons PROPERTIES LABELS unit)
    add_executable(n64c_test_rail_plate test_rail_plate.c)
    target_link_libraries(n64c_test_rail_plate PRIVATE n64compat m)
    target_compile_options(n64c_test_rail_plate PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME n64c_rail_plate COMMAND n64c_test_rail_plate)
    set_tests_properties(n64c_rail_plate PROPERTIES LABELS unit)
endif()
# These fixtures drive the diagnostic controls directly. Their own switch reader
# satisfies the symbol before the linker considers the package archive.
foreach(t pi_packed)
    if(TARGET n64c_test_${t})
        target_sources(n64c_test_${t} PRIVATE ../../code/debug/dbg_switches.c)
        target_compile_definitions(n64c_test_${t} PRIVATE RAGE_DEBUG_SWITCHES=1)
    endif()
endforeach()
set_tests_properties(n64c_alctl PROPERTIES LABELS unit)
set_tests_properties(n64c_cpak n64c_cpak_share n64c_si_pfs n64c_scsched PROPERTIES LABELS "unit;install")
if(N64C_M32)
    add_executable(n64c_test_guest_imports test_guest_imports.c)
    target_link_libraries(n64c_test_guest_imports PRIVATE n64compat)
    target_compile_options(n64c_test_guest_imports PRIVATE -Wall -Wextra -Werror)
    add_test(NAME n64c_guest_imports COMMAND n64c_test_guest_imports)
    set_tests_properties(n64c_guest_imports PROPERTIES LABELS unit)
    # Where a pointer is 32 bits wide the GUEST_* macros of the original C are its plain casts.
    add_executable(n64c_test_guest_macros test_guest_macros.c)
    target_include_directories(n64c_test_guest_macros PRIVATE .. ../../code)
    target_compile_options(n64c_test_guest_macros PRIVATE -Wall -Wextra -Werror)
    add_test(NAME n64c_guest_macros COMMAND n64c_test_guest_macros)
    set_tests_properties(n64c_guest_macros PROPERTIES LABELS unit)
endif()
if(RAGE_DECOMP_SRC AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT N64C_M32 AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(n64c_test_guest_macros test_guest_macros.c)
    target_link_libraries(n64c_test_guest_macros PRIVATE n64compat)
    target_include_directories(n64c_test_guest_macros PRIVATE .. ../../code ../boot)
    target_compile_options(n64c_test_guest_macros PRIVATE -Wall -Wextra -Werror)
    target_link_options(n64c_test_guest_macros PRIVATE -no-pie ${RAGE_IMAGE_BASE_LINK_FLAG})
    add_test(NAME n64c_guest_macros COMMAND n64c_test_guest_macros)
    set_tests_properties(n64c_guest_macros PROPERTIES LABELS unit)
    add_test(NAME n64c_host_text_words
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test_host_text_words.sh" "${PROJECT_SOURCE_DIR}")
    set_tests_properties(n64c_host_text_words PROPERTIES LABELS unit)
    add_test(NAME n64c_pose_prototypes
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test_pose_prototypes.sh" "${PROJECT_SOURCE_DIR}")
    set_tests_properties(n64c_pose_prototypes PROPERTIES LABELS unit)
    add_executable(n64c_test_game_guest_records
        game_guest_record_arena.c test_game_guest_records.c
        ../../code/audio/s_game_boot.c ../../code/audio/s_game_heap.c ../../code/audio/s_release_assets.c
        ../../code/game/src/FRONTEND/NODE/FRONTEND_OPENRESOURCEARCHIVE.c)
    target_link_libraries(n64c_test_game_guest_records PRIVATE n64compat)
    target_include_directories(n64c_test_game_guest_records PRIVATE .. ../../code ../boot)
    target_compile_definitions(n64c_test_game_guest_records PRIVATE
        VERSION_US_REV1 NON_MATCHING)
    target_compile_options(n64c_test_game_guest_records PRIVATE -Werror -ffunction-sections -fdata-sections
        -iquote "${CMAKE_CURRENT_SOURCE_DIR}/../../code/game/include"
        -include "${CMAKE_CURRENT_SOURCE_DIR}/../boot/native.h")
    target_link_options(n64c_test_game_guest_records PRIVATE -no-pie ${RAGE_IMAGE_BASE_LINK_FLAG} -Wl,--gc-sections)
    add_test(NAME n64c_game_guest_records COMMAND n64c_test_game_guest_records)
    set_tests_properties(n64c_game_guest_records PROPERTIES LABELS unit)
    add_executable(n64c_test_rdram_layouts test_rdram_layouts.c)
    target_link_libraries(n64c_test_rdram_layouts PRIVATE n64compat)
    target_include_directories(n64c_test_rdram_layouts PRIVATE .. ../../code ../boot ../../code/game/include)
    target_compile_definitions(n64c_test_rdram_layouts PRIVATE
        VERSION_US_REV1 NON_MATCHING _LANGUAGE_C F3DEX_GBI_2)
    target_compile_options(n64c_test_rdram_layouts PRIVATE -Wall -Wextra -Wno-unused-parameter -Werror
        -include "${CMAKE_CURRENT_SOURCE_DIR}/../boot/native.h")
    target_link_options(n64c_test_rdram_layouts PRIVATE -no-pie ${RAGE_IMAGE_BASE_LINK_FLAG})
    add_test(NAME n64c_rdram_layouts COMMAND n64c_test_rdram_layouts)
    set_tests_properties(n64c_rdram_layouts PROPERTIES LABELS unit)
endif()
if(RAGE_DECOMP_SRC AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID AND CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    add_test(NAME n64c_all_rdram_layouts
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test_all_rdram_layouts.sh"
            --compiler "${CMAKE_C_COMPILER}"
            --flag=-m64
            --source-dir "${PROJECT_SOURCE_DIR}"
            --work "${CMAKE_CURRENT_BINARY_DIR}/rdram-layouts-check")
    set_tests_properties(n64c_all_rdram_layouts PROPERTIES LABELS unit TIMEOUT 120)
endif()
if(N64C_M32 AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(n64c_test_pak_format_byte_arrays test_pak_format_byte_arrays.c)
    target_include_directories(n64c_test_pak_format_byte_arrays PRIVATE ../../code/game/include)
    target_compile_definitions(n64c_test_pak_format_byte_arrays PRIVATE VERSION_US_REV1)
    target_link_libraries(n64c_test_pak_format_byte_arrays PRIVATE n64compat)
    target_compile_options(n64c_test_pak_format_byte_arrays PRIVATE -Wall -Wextra -Werror)
    add_test(NAME n64c_pak_format_byte_arrays COMMAND n64c_test_pak_format_byte_arrays)
    set_tests_properties(n64c_pak_format_byte_arrays PROPERTIES LABELS unit)
endif()
add_executable(test_varargs test_varargs.c)
target_compile_options(test_varargs PRIVATE -Wall -Wextra -Werror)
add_test(NAME varargs COMMAND test_varargs)
set_tests_properties(varargs PROPERTIES LABELS unit)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID AND CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    # The 64-bit boot image: ELF64 objects, the typed callback table and its code word gate.
    add_test(NAME n64c_boot_image_elf64
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test_boot_image_elf64.sh"
            --builder "${RAGE_IMAGE_BUILD}"
            --codewords "${RAGE_CODEWORDS}"
            --compiler "${CMAKE_C_COMPILER}" --work "${CMAKE_CURRENT_BINARY_DIR}/boot-image-elf64")
    set_tests_properties(n64c_boot_image_elf64 PROPERTIES LABELS unit TIMEOUT 120)
endif()



if(N64C_M32)
    target_compile_options(n64c_test_memory PRIVATE -msse2 -mfpmath=sse)
    target_compile_options(n64c_test_memory_win PRIVATE -msse2 -mfpmath=sse)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_link_options(n64c_test_memory PRIVATE -no-pie ${RAGE_IMAGE_BASE_LINK_FLAG})
endif()
if(WIN32) # the windows live above 2 GB
    target_link_options(n64c_test_memory_win PRIVATE -Wl,--large-address-aware -Wl,--image-base=0x10000000 -Wl,--disable-dynamicbase -Wl,--stack,262144)
endif()
target_compile_definitions(n64c_test_memory PRIVATE BOOT_RECORD="${CMAKE_CURRENT_SOURCE_DIR}/data/boot_tlb_miss_800004.txt")
set_tests_properties(n64c_memory n64c_memory_win n64c_memory64 PROPERTIES TIMEOUT 20)


# test_frame mocks the scheduler, VI, memory and audio seams (halted, retraces, ram, tap) to drive frame.c alone. The
# TAS flavour (RAGE_DECOMP_COVERAGE) links the instrumented library whose trace hook pulls the real objects of those
# seams, so the mocks are duplicate definitions there: the test runs in the plain flavour only.
if(NOT RAGE_DECOMP_COVERAGE)
    add_executable(n64c_test_frame ../boot/frame.c ../boot/frame_rig.c ../boot/missing.c ../../code/debug/dbg_switches.c test_frame.c)
    target_compile_definitions(n64c_test_frame PRIVATE RAGE_DEBUG_SWITCHES=1)
    target_link_libraries(n64c_test_frame PRIVATE n64compat)
    target_compile_options(n64c_test_frame PRIVATE -Wall -Wextra -Werror)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_compile_definitions(n64c_test_frame PRIVATE N64C_FRAME_TEST_CLOCK)
        target_link_options(n64c_test_frame PRIVATE -Wl,--wrap=clock_gettime -Wl,--wrap=n64c_host_sleep_until)
    endif()
    add_custom_target(n64c_test_frame_capture DEPENDS n64c_test_frame)
    add_executable(n64c_test_pacing test_pacing.c)
    target_include_directories(n64c_test_pacing PRIVATE .. ../../code)
    target_compile_options(n64c_test_pacing PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(n64c_test_pacing PRIVATE m)
    add_test(NAME n64c_pacing COMMAND n64c_test_pacing)
    add_executable(n64c_test_pacing_sweep test_pacing_sweep.c)
    target_include_directories(n64c_test_pacing_sweep PRIVATE .. ../../code)
    target_compile_options(n64c_test_pacing_sweep PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(n64c_test_pacing_sweep PRIVATE m)
    add_test(NAME n64c_pacing_sweep COMMAND n64c_test_pacing_sweep)
    set_tests_properties(n64c_pacing_sweep PROPERTIES LABELS permutation TIMEOUT 60)
    set_tests_properties(n64c_pacing PROPERTIES LABELS unit TIMEOUT 10)
    add_executable(n64c_test_tick_equivalence test_tick_equivalence.c ../../code/qcommon/com_tick.c)
    target_include_directories(n64c_test_tick_equivalence PRIVATE .. ../../code)
    target_compile_options(n64c_test_tick_equivalence PRIVATE -Wall -Wextra -Werror)
    if(N64C_M32 AND NOT ANDROID)
        target_compile_options(n64c_test_tick_equivalence PRIVATE -m32 -msse2 -mfpmath=sse)
        target_link_options(n64c_test_tick_equivalence PRIVATE -m32)
    endif()
    add_test(NAME n64c_tick_equivalence COMMAND n64c_test_tick_equivalence)
    # A sweep of the tick model: slice work, over the 100 ms bar of the fast layers (cmake/test_layers.cmake).
    set_tests_properties(n64c_tick_equivalence PROPERTIES LABELS slice TIMEOUT 30)
    # The ring and clock model is compiled once in code/audio/tests (s_test_snd_dma).
    add_executable(n64c_test_fps_decouple test_fps_decouple.c $<TARGET_OBJECTS:s_test_snd_dma>)
    target_include_directories(n64c_test_fps_decouple PRIVATE .. ../../code)
    target_compile_options(n64c_test_fps_decouple PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(n64c_test_fps_decouple PRIVATE m)
    if(N64C_M32 AND NOT ANDROID)
        target_compile_options(n64c_test_fps_decouple PRIVATE -m32 -msse2 -mfpmath=sse)
        target_link_options(n64c_test_fps_decouple PRIVATE -m32)
    endif()
    add_test(NAME n64c_fps_decouple COMMAND n64c_test_fps_decouple)
    set_tests_properties(n64c_fps_decouple PROPERTIES LABELS unit TIMEOUT 30)
    add_executable(n64c_test_fps_matrix test_fps_matrix.c ../../code/audio/snd_dma.c)
    target_include_directories(n64c_test_fps_matrix PRIVATE .. ../../code)
    target_compile_options(n64c_test_fps_matrix PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(n64c_test_fps_matrix PRIVATE m)
    add_test(NAME n64c_fps_matrix COMMAND n64c_test_fps_matrix)
    set_tests_properties(n64c_fps_matrix PROPERTIES LABELS permutation TIMEOUT 120)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID AND NOT CMAKE_CROSSCOMPILING)
        add_executable(n64c_test_frame_pingpong ../boot/frame.c ../boot/frame_rig.c ../boot/missing.c ../../code/debug/dbg_switches.c test_frame_pingpong.c)
        target_compile_definitions(n64c_test_frame_pingpong PRIVATE RAGE_DEBUG_SWITCHES=1)
        target_link_libraries(n64c_test_frame_pingpong PRIVATE n64compat Threads::Threads)
        target_compile_options(n64c_test_frame_pingpong PRIVATE -Wall -Wextra -Werror)
        if(CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT N64C_M32)
            target_link_options(n64c_test_frame_pingpong PRIVATE -no-pie ${RAGE_IMAGE_BASE_LINK_FLAG})
        elseif(N64C_M32)
            target_compile_options(n64c_test_frame_pingpong PRIVATE -m32)
            target_link_options(n64c_test_frame_pingpong PRIVATE -m32)
        endif()
        add_test(NAME n64c_frame_pingpong COMMAND n64c_test_frame_pingpong)
        set_tests_properties(n64c_frame_pingpong PROPERTIES LABELS unit TIMEOUT 20)
    endif()
    add_test(NAME n64c_frame_capture COMMAND n64c_test_frame "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(n64c_frame_capture PROPERTIES LABELS unit)
endif()

set_tests_properties(n64c_interrupts PROPERTIES TIMEOUT 10)


# Fake SDL at the device boundary: exercise production mapping and SI without a window.
if(TARGET SDL3::SDL3-static)
    add_executable(n64c_test_input_sdl test_input_sdl.c ../../code/input/in_keyboard.c "${PROJECT_SOURCE_DIR}/code/ui/name_entry.c" ../../code/input/in_input.c ../../code/input/in_config.c ../../code/input/in_binds.c ../../code/input/in_assign.c "${PROJECT_SOURCE_DIR}/code/ui/button_icons.c" "${PROJECT_SOURCE_DIR}/code/ui/steel_caps.c" "${PROJECT_SOURCE_DIR}/code/ui/steel_data.c" "${PROJECT_SOURCE_DIR}/code/ui/ui_menu.c" "${PROJECT_SOURCE_DIR}/code/ui/prompt_marks.c" "${PROJECT_SOURCE_DIR}/code/ui/prompt_marks_table.c" ../../code/input/in_cont.c ../../code/input/in_cpak.c ../../code/input/in_pfs.c ../../code/debug/dbg_switches.c ../../code/input/in_rig.c)
    target_include_directories(n64c_test_input_sdl PRIVATE .. "${PROJECT_SOURCE_DIR}/code"
        $<TARGET_PROPERTY:SDL3::SDL3-static,INTERFACE_INCLUDE_DIRECTORIES>)
    target_compile_definitions(n64c_test_input_sdl PRIVATE IN_INPUT_SDL3 RAGE_DEBUG_SWITCHES=1)
    target_sources(n64c_test_input_sdl PRIVATE ../../code/input/in_look.c ../../code/input/in_mouse.c ../../code/input/in_host.c "${PROJECT_SOURCE_DIR}/code/ui/ui_frontend.c")
    target_include_directories(n64c_test_input_sdl PRIVATE "${PROJECT_SOURCE_DIR}/code/sys/n64")
    target_compile_options(n64c_test_input_sdl PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(n64c_test_input_sdl PRIVATE rw_afile Threads::Threads m)
    target_compile_features(n64c_test_input_sdl PRIVATE c_std_11)
    if(N64C_M32)
        target_compile_options(n64c_test_input_sdl PRIVATE -m32)
        target_link_options(n64c_test_input_sdl PRIVATE -m32)
    endif()
    add_test(NAME n64c_input_sdl COMMAND n64c_test_input_sdl)
    set_tests_properties(n64c_input_sdl PROPERTIES LABELS unit TIMEOUT 10)
endif()

# Mocked Windows API contract: context size/alignment is OS-owned, including XState.
add_executable(n64c_test_win_context test_win_context.c)
target_compile_options(n64c_test_win_context PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME n64c_win_context COMMAND n64c_test_win_context)
set_tests_properties(n64c_win_context PROPERTIES LABELS unit)

# The guest's placeholder ranges over a model of the Win32 rules; the module is OS-free, so it runs on every host.
add_executable(n64c_test_stack_place test_stack_place.c ../os/stack_place.c)
target_compile_options(n64c_test_stack_place PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME n64c_stack_place COMMAND n64c_test_stack_place)
set_tests_properties(n64c_stack_place PROPERTIES LABELS unit)
add_executable(n64c_test_win_space test_win_space.c ../os/win_space.c)
target_compile_options(n64c_test_win_space PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME n64c_win_space COMMAND n64c_test_win_space)
set_tests_properties(n64c_win_space PROPERTIES LABELS unit)

add_test(NAME n64c_pickup_ammo_bundle
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test_pickup_ammo_bundle.sh")
set_tests_properties(n64c_pickup_ammo_bundle PROPERTIES LABELS unit)

# Exercise the game's entry through the same manifest binding used by the release link.
if(UNIX)
    file(READ "${PROJECT_SOURCE_DIR}/code/sys/n64/manifest.json" pak_manifest)
    string(JSON pak_read_write GET "${pak_manifest}" bindings Pfs_ReadWriteFile)
    target_link_options(n64c_test_cpak PRIVATE "-Wl,--defsym,Pfs_ReadWriteFile=${pak_read_write}")
    target_compile_definitions(n64c_test_cpak PRIVATE TEST_PAK_GAME_ENTRY=1)
endif()

# US Rev 1 data layout regression.
add_executable(n64c_test_screen_substitution test_screen_substitution.c)
target_include_directories(n64c_test_screen_substitution PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../code/game/include")
target_compile_definitions(n64c_test_screen_substitution PRIVATE VERSION_US_REV1)
add_test(NAME n64c_screen_substitution COMMAND n64c_test_screen_substitution)
set_tests_properties(n64c_screen_substitution PROPERTIES LABELS unit)
add_executable(n64c_test_frag_tag_palette test_frag_tag_palette.c)
target_include_directories(n64c_test_frag_tag_palette PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../code/game/include")
target_compile_definitions(n64c_test_frag_tag_palette PRIVATE VERSION_US_REV1)
add_test(NAME n64c_frag_tag_palette COMMAND n64c_test_frag_tag_palette)
set_tests_properties(n64c_frag_tag_palette PROPERTIES LABELS unit)
add_executable(n64c_test_impact_twist_flags test_impact_twist_flags.c)
target_include_directories(n64c_test_impact_twist_flags PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../code/game/include")
add_test(NAME n64c_impact_twist_flags COMMAND n64c_test_impact_twist_flags)
set_tests_properties(n64c_impact_twist_flags PROPERTIES LABELS unit)
# US Rev 1 data layout regression.
add_executable(n64c_test_decoder_layout test_decoder_layout.c)
target_compile_definitions(n64c_test_decoder_layout PRIVATE VERSION_US_REV1)
add_test(NAME n64c_decoder_layout COMMAND n64c_test_decoder_layout)
set_tests_properties(n64c_decoder_layout PROPERTIES LABELS unit)

