# SPDX-License-Identifier: GPL-3.0-or-later
# The game source is owned code in code/game, forked from the decomp at the commit PROVENANCE.md names.
if((NOT RAGE_N64COMPAT_M32 AND NOT (CMAKE_SIZEOF_VOID_P EQUAL 8)) OR NOT TARGET n64compat)
    message(FATAL_ERROR "Original game C requires n64compat on 32-bit or a 64-bit target")
endif()
set(game_source_dir "${PROJECT_SOURCE_DIR}/code/game")
# Unit compiles go through the configure-time compiler launcher (ccache) too, so a fresh build tree is warm.
# The compiler of the original units is the project compiler (Clang 23) on every platform.
set(decomp_compiler "${CMAKE_C_COMPILER}")
set(decomp_cc ${CMAKE_C_COMPILER_LAUNCHER} "${decomp_compiler}")
set(decomp_adapter "${N64C_SHIM_DIR}/boot")
set(decomp_port "${RAGE_PORT_DIR}")
include("${N64C_SHIM_DIR}/cmake/sources.cmake")
n64c_source_files(decomp_inputs "${game_source_dir}")
string(TOUPPER "${CMAKE_BUILD_TYPE}" decomp_build_type)
separate_arguments(decomp_build_flags NATIVE_COMMAND
    "${CMAKE_C_FLAGS} ${CMAKE_C_FLAGS_${decomp_build_type}}")
# The units include the compat header from the build tree: a worktree path in a unit's preprocessed text (the include
# line marker) would give every checkout its own ccache key.
foreach(target n64compat rage_install rage_vfs rage_sha256 rw_native_controls rw_afile rw_renderer)
    if(TARGET ${target} AND RAGE_GUEST_TRAP_FLAGS)
        target_compile_options(${target} PRIVATE ${RAGE_GUEST_TRAP_FLAGS})
    endif()
endforeach()
set(decomp_clang_compat "${CMAKE_CURRENT_BINARY_DIR}/clang_compat.h")
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/packaging/android/clang_compat.h" "${decomp_clang_compat}" COPYONLY)
if(ANDROID)
    set(decomp_flags ${decomp_build_flags} -std=gnu89 -fno-strict-aliasing -fwrapv -ffunction-sections -fdata-sections)
    # Clang 23 targets the ABI itself (no -m32); the units go into a shared library.
    # Guest code runs with invalid-operation and divide-by-zero traps unmasked (osSetFpcCsr);
    # disable clang loop and SLP vectorization so inactive SIMD lanes never divide zero by zero.
    # On Android x86_64, Clang enforces the SysV psABI 16-byte alignment minimum on extern arrays
    # of 16 bytes or more even though guest RDRAM globals sit at 4- or 8-byte aligned addresses,
    # letting store merging emit aligned movaps stores that trap with SIGSEGV SI_KERNEL. Disable
    # implicit SSE vector ops on Android x86_64 so scalar and memory stores use unaligned-safe ops.
    set(android_arch_flags)
    if(CMAKE_SIZEOF_VOID_P EQUAL 4 AND CMAKE_SYSTEM_PROCESSOR MATCHES "^arm")
        list(APPEND android_arch_flags -marm)
    elseif(CMAKE_SIZEOF_VOID_P EQUAL 8 AND (ANDROID_ABI STREQUAL "x86_64" OR CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$"))
        list(APPEND android_arch_flags -mno-implicit-float)
    endif()
    # Clang 23 is not the NDK's Clang: it has no sysroot of its own, so the units name the NDK's bionic headers.
    list(APPEND decomp_flags "--target=${CMAKE_C_COMPILER_TARGET}" "--sysroot=${CMAKE_SYSROOT}" -fPIC -Wno-everything ${android_arch_flags}
        -Werror=unsequenced -fno-vectorize -fno-slp-vectorize -include "${decomp_clang_compat}")
else()
    if(RAGE_N64COMPAT_M32)
        set(decomp_flags ${decomp_build_flags} -m32 -std=gnu89 -fno-strict-aliasing
            -fwrapv -msse2 -mfpmath=sse -ffunction-sections -fdata-sections)
    else()
        set(decomp_flags ${decomp_build_flags} -std=gnu89 -fno-strict-aliasing
            -fwrapv -msse2 -mfpmath=sse -ffunction-sections -fdata-sections)
    endif()
    if(CMAKE_C_COMPILER_TARGET)
        # A cross build (mingw-w64): these custom commands run the compiler outside CMake's own command lines.
        list(PREPEND decomp_flags "--target=${CMAKE_C_COMPILER_TARGET}")
    endif()
    if(CMAKE_C_COMPILER_ID MATCHES "^(Clang|AppleClang)$")
        # The units are GNU C written against gcc's leniency: Clang 23 makes mismatched pointer and
        # integer to pointer arguments an error. On 64-bit x86_64, Clang also enforces SysV psABI
        # 16-byte alignment on extern arrays of 16+ bytes and emits aligned movaps stores against
        # 4-byte aligned guest RDRAM globals (SIGSEGV SI_KERNEL); match Android x86_64 with
        # -mno-implicit-float so memory stores stay unaligned-safe.
        list(APPEND decomp_flags -Werror=unsequenced -Wno-error=incompatible-pointer-types -Wno-error=int-conversion
            -Wno-error=incompatible-function-pointer-types ${RAGE_GUEST_TRAP_FLAGS})
        if(NOT RAGE_N64COMPAT_M32 AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
            list(APPEND decomp_flags -mno-implicit-float)
        endif()
    endif()
endif()
# The original units use custom commands rather than target compile options.
if(rage_release_path_maps AND CMAKE_C_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
    list(APPEND decomp_flags ${rage_release_path_maps})
endif()
# Runtime half of the host-ABI gates (shim boot/gates.py): a diagnostic flavour that reports undefined
# behaviour instead of waiting for it to crash. UBSan (undefined, bounds) runs in recover mode so one boot lists every
# site, and automatic locals start as a pattern so a read of an uninitialised local is the same value every run (the
# register garbage the MIPS code never had). It changes the program, so it is never shipped and never an acceptance
# gate: it is refused with testing on (the fl0 gate) and the binary says so on every boot.
option(RAGE_DECOMP_UBSAN "Diagnostic only: build the original units with UBSan and -ftrivial-auto-var-init=pattern" OFF)
if(RAGE_DECOMP_UBSAN)
    if(BUILD_TESTING)
        message(FATAL_ERROR "RAGE_DECOMP_UBSAN is a diagnostic flavour, never an acceptance gate: configure it with -DBUILD_TESTING=OFF")
    endif()
    message(WARNING "RAGE_DECOMP_UBSAN: diagnostic flavour (UBSan + pattern auto-init); never ship this binary")
    set(decomp_ubsan_flags -fsanitize=undefined,bounds -fsanitize-recover=undefined,bounds
        -ftrivial-auto-var-init=pattern)
    # RAGE_DECOMP_UBSAN_UNITS (a file of src/... paths, `gates.py --ubsan-units` writes it) limits the sanitizer to
    # the units the boot trace enters, so every other unit keeps the warm ccache objects of the plain flavour.
    set(RAGE_DECOMP_UBSAN_UNITS "" CACHE FILEPATH "Diagnostic UBSan flavour: only these units are sanitized (default: all)")
    set(decomp_ubsan_units)
    if(RAGE_DECOMP_UBSAN_UNITS)
        file(STRINGS "${RAGE_DECOMP_UBSAN_UNITS}" decomp_ubsan_units)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${RAGE_DECOMP_UBSAN_UNITS}")
    endif()
endif()
# Sanitizer flavour (tas play --sanitize): AddressSanitizer + UBSan on the original units, the shim and the
# game's own glue, every report recoverable so one run lists many (ASAN_OPTIONS halt_on_error=0, set by tas play). Unlike
# RAGE_DECOMP_UBSAN it does not change the program's values (no auto-var-init), so a replay follows the plain build's
# polls. A separate build directory, never the page's port; refused with testing on like the UBSan flavour.
option(RAGE_DECOMP_SANITIZE "Diagnostic only: build the original units, the shim and the game with ASan and UBSan, recoverable" OFF)
if(RAGE_DECOMP_SANITIZE)
    if(RAGE_DECOMP_UBSAN OR RAGE_DECOMP_COVERAGE)
        message(FATAL_ERROR "RAGE_DECOMP_SANITIZE excludes RAGE_DECOMP_UBSAN and RAGE_DECOMP_COVERAGE")
    endif()
    if(BUILD_TESTING)
        message(FATAL_ERROR "RAGE_DECOMP_SANITIZE is a diagnostic flavour, never an acceptance gate: configure it with -DBUILD_TESTING=OFF")
    endif()
    message(WARNING "RAGE_DECOMP_SANITIZE: diagnostic flavour (ASan + UBSan, recoverable); never ship this binary")
    set(decomp_san_flags -fsanitize=address,undefined,bounds -fsanitize-recover=address,undefined,bounds
        -fno-omit-frame-pointer -g --param asan-globals=0)
    target_compile_options(n64compat PRIVATE ${decomp_san_flags})
    target_link_options(n64compat PUBLIC -fsanitize=address,undefined,bounds)
endif()
# Boot hit census: every original function reports its entry to decomp/trace.c.
option(RAGE_DECOMP_TRACE "Instrument the original units; the boot prints boot-step: n/932 at each first hit" ON)
# The TAS port flavour (RAGE_DECOMP_COVERAGE) also streams the run's reach: the shim's trace.c census is the one entry hook
# for both, so coverage implies trace (section 10a of the runner plan; the shim reads N64C_REACH_ROWS at start).
if(RAGE_DECOMP_COVERAGE AND NOT RAGE_DECOMP_TRACE)
    set(RAGE_DECOMP_TRACE ON CACHE BOOL "Instrument the original units (forced on by RAGE_DECOMP_COVERAGE)" FORCE)
endif()
# The census, the call recorder and the run-on boot (boot/trace.c, boot/runon.c) are units of the debug flavour: every one
# reads its switches through n64c_debug_env, which answers nothing without RAGE_DEBUG_SWITCHES.
if(RAGE_DECOMP_TRACE AND NOT RAGE_DEBUG_SWITCHES)
    message(FATAL_ERROR "RAGE_DECOMP_TRACE needs the debug flavour: configure with -DRAGE_DEBUG_SWITCHES=ON or -DRAGE_DECOMP_TRACE=OFF")
endif()
# Original units use custom compiler commands, so source COMPILE_OPTIONS do not reach them.
if(RAGE_DECOMP_TRACE)
    list(APPEND decomp_flags -finstrument-functions -fno-omit-frame-pointer)
endif()
# The same build is the walk's run-on diagnostic boot (decomp/runon.c, N64C_RUN_ON=1): frame pointers let it return
# from the original function a failure happened in, so one boot lists every failure.
# gcov coverage (tas coverage; the dump hooks are the shim's boot/coverage.c): the original units are compiled with GCC's
# own --coverage and the executable links libgcov, so each replay leaves .gcda counters (GCOV_PREFIX = the run folder)
# that gcovr turns into per-run JSON and one unioned HTML report. It is a build flavour of the page's port, not a second
# build per run. Its units keep the object cache: the --coverage flags key them apart from a plain build's, each .gcno
# is an output the cache restores (naming the tree it is restored in), so a coverage build in a fresh tree restores
# its unchanged units instead of compiling every one (642-678 CPU s, 10-25). Frame pointers stay: the units boot
# only with them (a build without -finstrument-functions and without them stops at a missing code pointer).
option(RAGE_DECOMP_COVERAGE "Build the original units with --coverage and dump the counters on every exit path" OFF)
if(RAGE_DECOMP_COVERAGE)
    list(APPEND decomp_flags --coverage -fno-omit-frame-pointer)
    # The line markers of a unit name its source as ragewars-decomp/..., relative to the build tree; gcov resolves them here.
    file(CREATE_LINK "${game_source_dir}" "${CMAKE_CURRENT_BINARY_DIR}/ragewars-decomp" SYMBOLIC)
endif()
# The flags are not a file dependency of the unit commands: a stamp that changes with them rebuilds the units.
string(REPLACE ";" " " decomp_flags_text "${decomp_flags}")
if(RAGE_DECOMP_SANITIZE)
    string(APPEND decomp_flags_text " sanitize:${decomp_san_flags}")
endif()
if(RAGE_DECOMP_UBSAN)
    string(APPEND decomp_flags_text " ubsan:${decomp_ubsan_flags}:${decomp_ubsan_units}")
endif()
string(APPEND decomp_flags_text " native-settings")
if(RAGE_NO_SDK_AUDIO)
    string(APPEND decomp_flags_text " (no SDK audio)")
endif()
configure_file("${decomp_adapter}/flags.stamp.in" "${CMAKE_CURRENT_BINARY_DIR}/decomp-flags.stamp" @ONLY)
# Every build tree emits the same preprocessed unit (line markers and __FILE__ name the source root and the adapter,
# not this tree). One object cache covers every step, including the compiler's preprocessing output.
include("${CMAKE_CURRENT_LIST_DIR}/decomp_cache.cmake")
rage_decomp_configure_caches()
# The port tree itself is in every unit command (N64C_PORT_DIR, the depfile transform's source dir): mapped like the
# other inputs so a unit key does not name the worktree and the object cache serves every checkout of the same commit.
set(decomp_tree_maps --map "${RAGE_PORT_DIR}=port" --map "${CMAKE_SOURCE_DIR}=monkeywars")
set(decomp_unit_cache)
set(decomp_strict_cache)
set(decomp_image_cache)
if(RAGE_DECOMP_OBJECT_CACHE)
    set(decomp_unit_cache --root "${CMAKE_CURRENT_BINARY_DIR}"
        --map "${game_source_dir}=ragewars-decomp"
        --map "${decomp_adapter}=boot" --map "${N64C_SHIM_DIR}=shim" ${decomp_tree_maps})
    set(decomp_image_cache --objcache "${RAGE_DECOMP_OBJECT_CACHE}" ${decomp_unit_cache})
    list(APPEND decomp_unit_cache --compiler "${decomp_compiler}")
    # Strict units keep their preprocessed output in a separate cache.
    set(decomp_strict_cache --objcache "${RAGE_DECOMP_OBJECT_CACHE}/strict" ${decomp_unit_cache})
    list(PREPEND decomp_unit_cache --objcache "${RAGE_DECOMP_OBJECT_CACHE}")
endif()
set(decomp_prepare_maps --map "${game_source_dir}=ragewars-decomp"
    --map "${decomp_adapter}=boot" --map "${N64C_SHIM_DIR}=shim" ${decomp_tree_maps})
# An image unit's object is only read for its bytes, sizes and relocations (boot/image_build.c), never linked. A COFF object has no
# symbol sizes (and pads a section to its alignment), so on Windows the image units are compiled with the same Clang 23
# for a Linux ELF target, laid out the way mingw-w64 lays out structures (8-byte alignment of double and long long,
# Microsoft bit-fields).
set(decomp_image_compiler "${decomp_compiler}")
set(decomp_image_flags)
set(decomp_image_base_flags ${decomp_flags})
if(WIN32)
    # The mingw gcc installation and runtime flags belong to the Windows target, not to the Linux ELF image objects.
    list(FILTER decomp_image_base_flags EXCLUDE REGEX "^(--gcc-install-dir=|-static-libgcc$|-static-libstdc\\+\\+$)")
    if(RAGE_N64COMPAT_M32)
        set(decomp_image_flags --target=i686-linux-gnu -malign-double -mms-bitfields)
    else()
        set(decomp_image_flags --target=x86_64-linux-gnu -mms-bitfields)
    endif()
endif()
if(decomp_image_cache)
    list(APPEND decomp_image_cache --compiler "${decomp_image_compiler}")
endif()
set(decomp_preprocess -DNON_MATCHING -DVERSION_US_REV1 -D_LANGUAGE_C -DF3DEX_GBI_2
    -include "${decomp_adapter}/native.h"
    "-I${N64C_SHIM_DIR}/boot"
    "-I${game_source_dir}/include") # original C imports only the hand-written shim and game declarations
list(APPEND decomp_preprocess "-I${N64C_SHIM_DIR}" "-I${PROJECT_SOURCE_DIR}/code")
# Guest callers resolve through the shim archive, which autogen inspects for host definitions.
target_sources(n64compat PRIVATE "${PROJECT_SOURCE_DIR}/code/ui/native_options_control.c")
if(RAGE_DECOMP_TRACE)
    # Trace native entries too. The crash reporter (rw_crash) is not in n64compat, so it never calls the trace hooks.
    get_target_property(trace_sources n64compat SOURCES)
    set_property(SOURCE ${trace_sources} APPEND PROPERTY COMPILE_OPTIONS
        "$<$<STREQUAL:$<TARGET_PROPERTY:NAME>,n64compat>:-finstrument-functions>")
    target_compile_options(n64compat PRIVATE -fno-omit-frame-pointer)
    target_compile_definitions(n64compat PRIVATE RAGE_DECOMP_TRACE=1)
endif()
# Explicit original boot closure. The complete archive remains an independent
# compile gate; unresolved upstream units are recorded stops in the project input.
set(decomp_manifest "${decomp_port}/manifest.json")
set(release_image_source_define -DRAGE_BOOT_IMAGE_SOURCE=1)
if(RAGE_NO_SDK_AUDIO)
    if(RAGE_DECOMP_TRACE)
        message(FATAL_ERROR "RAGE_NO_SDK_AUDIO requires a non-traced game")
    endif()
    set(audio_release_rules "${decomp_adapter}/audio-release-bindings.txt")
    file(STRINGS "${audio_release_rules}" audio_release_bindings)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${audio_release_rules}")
    foreach(binding IN LISTS audio_release_bindings)
        list(APPEND audio_release_defines "-D${binding}")
    endforeach()
    set(no_sdk_audio_arg --no-sdk-audio)
    set(no_sdk_audio_define -DRAGE_NO_SDK_AUDIO=1)
    set(release_image_source_define -DRAGE_BOOT_IMAGE_SOURCE=1)
    set(audio_release_manifest "${CMAKE_CURRENT_BINARY_DIR}/no-sdk-audio.manifest.json")
    set(release_facts "${decomp_port}/release-image.json")
    execute_process(COMMAND "${RAGE_IMAGE_SELECT}" release "${game_source_dir}" "${decomp_manifest}"
        "${release_facts}" "${audio_release_rules}" OUTPUT_FILE "${audio_release_manifest}"
        COMMAND_ERROR_IS_FATAL ANY)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${decomp_manifest}" "${release_facts}")
    set(decomp_manifest "${audio_release_manifest}")
    list(FILTER decomp_inputs EXCLUDE REGEX "/src/ENGINE/AUDIO/AUDIOMGR/(AUDIOMGR|AUDIOMGR_WORKER_DMA_AND_FRAME)[.]c$")
endif()
# The boot closure (sources, stops) is read at configure time: a manifest edit reconfigures.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${decomp_manifest}"
    "${game_source_dir}/versions/us-rev1/symbol_addrs.txt" "${game_source_dir}/versions/us-rev1/aliases.txt" ${decomp_inputs})
# One pass selects resident and overlay data and excludes data-only units from the archive.
set(all_dir "${CMAKE_CURRENT_BINARY_DIR}/decomp-all")
file(MAKE_DIRECTORY "${all_dir}")
string(REPLACE "${game_source_dir}/" "" archive_inputs "${decomp_inputs}")
string(REPLACE ";" "\n" archive_lines "${archive_inputs}")
file(WRITE "${all_dir}/inputs.txt" "${archive_lines}\n")
execute_process(COMMAND "${RAGE_IMAGE_SELECT}" "${game_source_dir}" "${decomp_manifest}"
        "${all_dir}/image-units.txt" "${all_dir}/inputs.txt" "${all_dir}/archive-plan.txt"
        "${all_dir}/boot-units.txt" ${no_sdk_audio_arg}
    OUTPUT_VARIABLE image_units RESULT_VARIABLE image_status)
if(NOT image_status EQUAL 0 OR image_units STREQUAL "")
    message(FATAL_ERROR "Original data image units could not be selected")
endif()
file(SIZE "${all_dir}/image-units.txt" data_size)
if(NOT data_size)
    message(FATAL_ERROR "Original data-only image units could not be selected")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${game_source_dir}/layout.json")
file(STRINGS "${all_dir}/archive-plan.txt" archive_units)
if(RAGE_NATIVE_RELEASE_AUDIO)
    if(RAGE_DECOMP_TRACE OR NOT TARGET SDL3::SDL3-static)
        message(FATAL_ERROR "Native release audio requires a non-traced game with SDL3")
    endif()
    include("${N64C_SHIM_DIR}/cmake/native_mixer.cmake")
    add_library(rage_release_audio STATIC "${N64C_SHIM_DIR}/mixer/release_audio_runtime.c")
    # The capture of the debug flavour (n64c_debug.h), or its empty stand-in.
    if(RAGE_DEBUG_SWITCHES)
        target_sources(rage_release_audio PRIVATE "${N64C_SHIM_DIR}/mixer/release_audio_rig.c")
    else()
        target_sources(rage_release_audio PRIVATE "${N64C_SHIM_DIR}/mixer/release_audio_rig_off.c")
    endif()
    if(RAGE_NO_SDK_AUDIO)
        target_sources(rage_release_audio PRIVATE
            "${N64C_SHIM_DIR}/mixer/audio_game_boot.c"
            "${N64C_SHIM_DIR}/mixer/audio_game_heap.c"
            "${N64C_SHIM_DIR}/mixer/audio_game_players.c")
        target_compile_definitions(rage_release_audio PRIVATE RAGE_NO_SDK_AUDIO=1)
    endif()
    target_include_directories(rage_release_audio PRIVATE "${N64C_SHIM_DIR}")
    target_compile_options(rage_release_audio PRIVATE -iquote "${game_source_dir}/include")
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86|i[3-6]86|AMD64|x86_64)$")
        target_compile_options(rage_release_audio PRIVATE -msse2 -mfpmath=sse)
    endif()
    foreach(audio_target rage_release_audio n64c_native_mixer n64c_mixout_sdl)
        if(TARGET ${audio_target} AND RAGE_GUEST_TRAP_FLAGS)
            target_compile_options(${audio_target} PRIVATE ${RAGE_GUEST_TRAP_FLAGS})
        endif()
    endforeach()
    target_link_libraries(rage_release_audio PRIVATE n64c_mixout_sdl)
    target_compile_features(rage_release_audio PRIVATE c_std_11)
endif()
add_library(rw_native_settings STATIC "${decomp_port}/native_settings.c"
    "${PROJECT_SOURCE_DIR}/code/qcommon/com_main.c")
# This is the archive backend of the game executable. Other common config consumers retain their own backend.
target_compile_definitions(rw_native_settings PRIVATE RAGE_NATIVE_CONFIG_IO=1)
target_include_directories(rw_native_settings PUBLIC "${decomp_port}"
    PRIVATE "${PROJECT_SOURCE_DIR}/code" "${N64C_SHIM_DIR}")
target_link_libraries(rw_native_settings PUBLIC rw_common rw_native_controls)
if(NOT WIN32)
    target_link_libraries(rw_native_settings PRIVATE m)
endif()
target_link_libraries(n64compat PRIVATE rw_native_settings)
rw_warnings(rw_native_settings)
if(BUILD_TESTING AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(test_native_schema "${PROJECT_SOURCE_DIR}/tests/common/test_native_schema.c")
    target_include_directories(test_native_schema PRIVATE "${N64C_SHIM_DIR}")
    target_link_libraries(test_native_schema PRIVATE rw_native_settings rw_afile Threads::Threads)
    if(TARGET rw_n64_platform)
        target_link_libraries(test_native_schema PRIVATE rw_n64_platform)
    else()
        target_link_libraries(test_native_schema PRIVATE rw_platform)
    endif()
    target_link_options(test_native_schema PRIVATE "LINKER:--wrap=fsync")
    rw_warnings(test_native_schema)
    add_test(NAME native_schema COMMAND test_native_schema "${CMAKE_CURRENT_BINARY_DIR}/native-schema-unit")
    set_tests_properties(native_schema PROPERTIES LABELS unit)
endif()
if(NOT TARGET rage_mod_vorbis)
    rage_dep(lus_stb https://github.com/nothings/stb.git 0bc88af4de5fb022db643c2d8e549a0927749354
        GIT_SHALLOW FALSE
        SOURCE_SUBDIR fetch-only)
    FetchContent_MakeAvailable(lus_stb)
endif()
add_library(rage_mods STATIC "${decomp_port}/mods.c")
add_library(rage_mod_vorbis STATIC "${lus_stb_SOURCE_DIR}/stb_vorbis.c")
target_compile_definitions(rage_mod_vorbis PRIVATE STB_VORBIS_NO_STDIO)
set_target_properties(rage_mods PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_link_libraries(rage_mods PRIVATE rw_native_controls rage_vfs rage_mod_vorbis SDL3::SDL3-static)
if(NOT WIN32)
    target_link_libraries(rage_mods PRIVATE m)
endif()
target_include_directories(rage_mods PUBLIC "${decomp_port}")
target_include_directories(rage_mods SYSTEM PRIVATE "${lus_stb_SOURCE_DIR}")
target_compile_options(rage_mods PRIVATE -Wall -Wextra -Werror)
if(BUILD_TESTING)
    add_executable(test_mods "${PROJECT_SOURCE_DIR}/tests/install/test_mods.c")
    set_target_properties(test_mods PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    target_link_libraries(test_mods PRIVATE rage_mods SDL3::SDL3-static)
    add_test(NAME mods_fixture COMMAND "${RAGE_FIXTURES}" mods
        "${PROJECT_SOURCE_DIR}/examples/mods/Arcade" "${CMAKE_CURRENT_BINARY_DIR}/mods-unit")
    set_tests_properties(mods_fixture PROPERTIES LABELS unit FIXTURES_SETUP mods_assets)
    add_test(NAME mods COMMAND test_mods
        "${CMAKE_CURRENT_BINARY_DIR}/mods-unit")
    set_tests_properties(mods PROPERTIES LABELS unit FIXTURES_REQUIRED mods_assets)
endif()
foreach(consumer IN ITEMS rage_release_audio)
    if(TARGET ${consumer})
        target_link_libraries(${consumer} PRIVATE rage_mods)
    endif()
endforeach()
if(RAGE_GUEST_TRAP_FLAGS)
    foreach(native_target rw_native_settings rage_mods rage_mod_vorbis)
        if(TARGET ${native_target})
            target_compile_options(${native_target} PRIVATE ${RAGE_GUEST_TRAP_FLAGS})
        endif()
    endforeach()
endif()
set(decomp_objects)
set(archive_objects)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/decomp-units.tsv" "source\ttarget\n")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/decomp-sources.txt" "")
# Unit depfiles already contain absolute targets and dependencies. Passing them directly to Ninja avoids
# a redundant CMake path-transform process for each of the roughly 5,000 cached units. Keep this scoped
# to these commands; other generators retain their normal depfile behavior.
cmake_policy(PUSH)
if(CMAKE_GENERATOR MATCHES "^Ninja")
    cmake_policy(SET CMP0116 OLD)
endif()
# Each group runs one native step runner and shares a depfile.
# Units are dealt to groups round robin, so the units of one directory (which share headers and
# change together) land in different groups and compile side by side. 0 groups: one rule a unit, as before.
set(RAGE_DECOMP_UNIT_GROUPS 64 CACHE STRING "Build rules that serve the original units (0: one a unit)")
set(decomp_group_dir "${CMAKE_CURRENT_BINARY_DIR}/decomp-groups")
# A group is built whole, so a group holds only units that the same targets need: the archive units (libdecomp_all),
# the boot closure (the archive, the image and the game), the units only the whole decomp library builds, and the
# data image units (the image). A target then builds the objects it built when each unit had its own rule.
file(STRINGS "${all_dir}/boot-units.txt" decomp_boot_units)
set(decomp_arch_groups ${RAGE_DECOMP_UNIT_GROUPS})
set(decomp_boot_groups 0)
set(decomp_rest_groups 0)
set(decomp_image_groups 0)
if(RAGE_DECOMP_UNIT_GROUPS GREATER 0)  # the other kinds are smaller: an eighth, a quarter and an eighth as many
    math(EXPR decomp_boot_groups "(${RAGE_DECOMP_UNIT_GROUPS} + 7) / 8")
    math(EXPR decomp_rest_groups "(${RAGE_DECOMP_UNIT_GROUPS} + 3) / 4")
    math(EXPR decomp_image_groups "(${RAGE_DECOMP_UNIT_GROUPS} + 7) / 8")
endif()
set(decomp_group_slots)
# decomp_group_add(KIND INDEX): the unit described by unit_words, unit_outs and unit_deps joins its group.
macro(decomp_group_add kind index)
    if(RAGE_DECOMP_UNIT_GROUPS GREATER 0)
        math(EXPR decomp_slot "${index} % ${decomp_${kind}_groups}")
    else()
        set(decomp_slot "${index}")
    endif()
    set(decomp_slot "${kind}${decomp_slot}")
    if(NOT decomp_slot IN_LIST decomp_group_slots)
        list(APPEND decomp_group_slots "${decomp_slot}")
    endif()
    list(JOIN unit_words "\n" decomp_unit_text)
    string(APPEND decomp_group_text_${decomp_slot} "@unit\n${decomp_unit_text}\n")
    list(APPEND decomp_group_outs_${decomp_slot} ${unit_outs})
    list(APPEND decomp_group_deps_${decomp_slot} ${unit_deps})
endmacro()
set(decomp_unit_index 0)
foreach(input IN LISTS decomp_inputs)
    file(RELATIVE_PATH relative "${game_source_dir}" "${input}")
    string(SHA256 key "${relative}")
    string(SUBSTRING "${key}" 0 16 key)
    set(base "${CMAKE_CURRENT_BINARY_DIR}/decomp/${relative}")
    set(unit_flags ${decomp_flags})
    # A unit is compiled from its preprocessed text (-x cpp-output), which already holds the compat header. Passing
    # -include there as well hands the compiler cache a preprocessor option with no preprocessing to apply it to.
    list(FIND unit_flags -include unit_include_at)
    if(NOT unit_include_at EQUAL -1)
        math(EXPR unit_include_end "${unit_include_at} + 1")
        list(REMOVE_AT unit_flags ${unit_include_at} ${unit_include_end})
    endif()
    # Release TAS faults need PC-to-source lines. Minimal debug info keeps lines
    # and function names without locals/types, at no runtime cost. Keep this out
    # of preprocessing flags because it only affects code generation.
    # Debug/RelWithDebInfo and sanitizer builds retain their fuller -g.
    if(decomp_build_type MATCHES "^(RELEASE|MINSIZEREL)$")
        list(APPEND unit_flags -g1)
    endif()
    set(unit_extra)
    if(RAGE_NATIVE_RELEASE_AUDIO AND relative STREQUAL "src/ENGINE/AUDIO/SOUND/SOUND.c")
        list(APPEND unit_extra -DRAGE_NATIVE_RELEASE_AUDIO=1)
    endif()
    if(RAGE_NO_SDK_AUDIO)
        list(APPEND unit_extra ${no_sdk_audio_define})
        list(APPEND unit_extra ${audio_release_defines})
    endif()
    if(RAGE_DECOMP_UBSAN AND (NOT decomp_ubsan_units OR relative IN_LIST decomp_ubsan_units))
        list(APPEND unit_flags ${decomp_ubsan_flags})
    endif()
    if(RAGE_DECOMP_SANITIZE)
        list(APPEND unit_flags ${decomp_san_flags})
    endif()
    if(relative IN_LIST decomp_boot_units)
        set(unit_kind boot)
    elseif(relative IN_LIST archive_units)
        set(unit_kind arch)
    else()
        set(unit_kind rest)
    endif()
    set(decomp_cov_outs)
    if(RAGE_DECOMP_COVERAGE)  # gcc names a unit's notes after its object: base.gcno, base.stubs.gcno
        set(decomp_cov_outs --out "${base}.gcno" --out "${base}.stubs.gcno")
    endif()
    # One unit owns its preprocessing, body and stubs. Unrelated compile errors
    # do not prevent building another unit or inventorying its missing symbols.
    if(relative IN_LIST archive_units)
        # The .i is not an output here: a restored unit never writes one (gates.py preprocesses a unit it finds none for).
        set(unit_outs "${base}.stubs.c" "${base}.json" "${base}.o" "${base}.stubs.o")
        set(unit_deps "${input}")
        set(unit_words
                --base "${base}" --source "${relative}" ${decomp_unit_cache}
                --out "${base}.o" --out "${base}.stubs.o" --out "${base}.json" --out "${base}.stubs.c"
                --out "${base}.failed" ${decomp_cov_outs} --drop "${base}.i" --depfile "${base}.d" --dep-target "${base}.o" --
                "${RAGE_PREPARE}"
                    --compiler "${decomp_compiler}" --source "${input}"
                    --output "${base}.i" --stubs "${base}.stubs.c"
                    --inventory "${base}.json" --depfile "${base}.d" ${decomp_prepare_maps}
                    -- ${decomp_flags} ${unit_extra} ${decomp_preprocess}
                ---
                ${decomp_cc} ${unit_flags} -x cpp-output -c "${base}.i" -o "${base}.o"
                ---
                ${decomp_cc} ${decomp_flags} -x c -c "${base}.stubs.c" -o "${base}.stubs.o")
        decomp_group_add(${unit_kind} ${decomp_unit_index})
        list(APPEND archive_objects "${base}.o" "${base}.stubs.o")
    else()
        set(unit_outs "${base}.i" "${base}.stubs.c" "${base}.json" "${base}.o" "${base}.stubs.o")
        set(unit_deps "${input}")
        set(unit_words
                --base "${base}" --source "${relative}" ${decomp_strict_cache}
                --out "${base}.i" --out "${base}.stubs.c" --out "${base}.json"
                --out "${base}.o" --out "${base}.stubs.o" --out "${base}.failed" ${decomp_cov_outs}
                --depfile "${base}.d" --dep-target "${base}.i" --
                "${RAGE_PREPARE}"
                    --compiler "${decomp_compiler}" --source "${input}"
                    --output "${base}.i" --stubs "${base}.stubs.c"
                    --inventory "${base}.json" --depfile "${base}.d" ${decomp_prepare_maps}
                    -- ${decomp_flags} ${unit_extra} ${decomp_preprocess}
                ---
                ${decomp_cc} ${unit_flags} -x cpp-output -c "${base}.i" -o "${base}.o"
                ---
                ${decomp_cc} ${decomp_flags} -x c -c "${base}.stubs.c" -o "${base}.stubs.o")
        decomp_group_add(${unit_kind} ${decomp_unit_index})
    endif()
    math(EXPR decomp_unit_index "${decomp_unit_index} + 1")
    add_custom_target(decomp_unit_${key} DEPENDS "${base}.o" "${base}.stubs.o")
    list(APPEND decomp_objects "${base}.o" "${base}.stubs.o")
    file(APPEND "${CMAKE_CURRENT_BINARY_DIR}/decomp-units.tsv"
        "${relative}\tdecomp_unit_${key}\n")
    file(APPEND "${CMAKE_CURRENT_BINARY_DIR}/decomp-sources.txt" "${input}\n")
endforeach()
set_source_files_properties(${decomp_objects} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
rage_profile_attach(n64compat)
add_library(rage_decomp STATIC EXCLUDE_FROM_ALL ${decomp_objects} "${decomp_adapter}/missing.c")
target_link_libraries(rage_decomp PUBLIC n64compat)
# The archive is deliberately not a boot executable. A link must resolve real
# data and platform calls before the frame gate can execute the original game.
list(LENGTH decomp_inputs decomp_count)
message(STATUS "Original us-rev1 C: ${decomp_count} inputs from ${game_source_dir}")

set(boot_generated "${CMAKE_CURRENT_BINARY_DIR}/decomp-boot")
# The manifest the bindings, stops and trace table come from: the committed one plus every name nothing defines,
# routed at build time by image_select autogen (so a pin bump needs no link round).
set(effective_manifest "${boot_generated}/us_rev1.effective.json")
add_custom_command(OUTPUT "${boot_generated}/bindings.c" "${boot_generated}/bindings.ld"
    COMMAND ${CMAKE_COMMAND} -E env ${rage_boot_env} "${RAGE_IMAGE_SELECT}" bindings --shim "${N64C_SHIM_DIR}"
        --manifest "${effective_manifest}" --source "${game_source_dir}"
        --output "${boot_generated}"
    DEPENDS "${effective_manifest}" "${RAGE_IMAGE_SELECT}"
        "${decomp_adapter}/shim-bindings.txt"
        "${game_source_dir}/versions/us-rev1/symbol_addrs.txt"
        "${game_source_dir}/blobs.toml"
    VERBATIM)
set(boot_objects)
foreach(relative IN LISTS decomp_boot_units)
    if(NOT "${game_source_dir}/${relative}" IN_LIST decomp_inputs)
        message(FATAL_ERROR "Unknown boot source ${relative}")
    endif()
    list(APPEND boot_objects "${CMAKE_CURRENT_BINARY_DIR}/decomp/${relative}.o"
        "${CMAKE_CURRENT_BINARY_DIR}/decomp/${relative}.stubs.o")
endforeach()
set(image_objects)
set(decomp_image_index 0)
foreach(relative IN LISTS image_units)
    set(image_object "${CMAKE_CURRENT_BINARY_DIR}/decomp-image/${relative}.o")
    set(unit_outs "${image_object}")
    set(unit_deps "${game_source_dir}/${relative}")
    set(unit_words --base "${image_object}"
            --source "${relative}" ${decomp_image_cache} --out "${image_object}" --out "${image_object}.err"
            --depfile "${image_object}.d" --
            sh "${decomp_adapter}/image_unit.sh" "${decomp_image_compiler}"
            "${game_source_dir}/${relative}" "${image_object}"
            ${decomp_image_base_flags} ${decomp_image_flags} ${decomp_preprocess} ${no_sdk_audio_define} ${release_image_source_define})
    decomp_group_add(image ${decomp_image_index})
    math(EXPR decomp_image_index "${decomp_image_index} + 1")
    list(APPEND image_objects "${image_object}")
endforeach()
# One rule a group. The words of its units go to a file (a group is far past the size of one command argument), written
# when the build files are generated so that a flag in them is expanded; the rule depends on that file, so a changed
# flag runs the group.
foreach(slot IN LISTS decomp_group_slots)
    set(group_args "${decomp_group_dir}/${slot}.args")
    set(group_depfile "${decomp_group_dir}/${slot}.d")
    file(GENERATE OUTPUT "${group_args}" CONTENT "${decomp_group_text_${slot}}")
    list(GET decomp_group_outs_${slot} 0 group_first)
    set(group_deps ${decomp_group_deps_${slot}} "${group_args}"
        "${decomp_adapter}/native.h" "${RAGE_UNITSTEP}"
        "${CMAKE_CURRENT_BINARY_DIR}/decomp-flags.stamp")
    if(slot MATCHES "^image")
        list(APPEND group_deps "${decomp_adapter}/image_unit.sh")
    else()
        list(APPEND group_deps "${RAGE_PREPARE}" ${audio_release_rules})
    endif()
    add_custom_command(OUTPUT ${decomp_group_outs_${slot}}
        COMMAND ${RAGE_BUILD_ENV} "${RAGE_UNITSTEP}"
            --group-depfile "${group_depfile}" --group-target "${group_first}" "@${group_args}"
        DEPENDS ${group_deps}
        DEPFILE "${group_depfile}" COMMAND_EXPAND_LISTS VERBATIM)
endforeach()
cmake_policy(POP)
string(REPLACE ";" "\n" image_object_lines "${image_objects}")
string(REPLACE ";" "\n" boot_object_lines "${boot_objects}")
file(WRITE "${boot_generated}/image-objects.txt" "${image_object_lines}\n")
file(WRITE "${boot_generated}/linked-objects.txt" "${boot_object_lines}\n")
# With the user ROM the image also binds raw code addresses the cartridge shows (image_build.c).
set(image_rom_args)
if(RAGE_DECOMP_ROM AND EXISTS "${RAGE_DECOMP_ROM}" AND NOT IS_DIRECTORY "${RAGE_DECOMP_ROM}")
    set(image_rom_args --rom "${RAGE_DECOMP_ROM}")
    if(RAGE_NO_SDK_AUDIO)
        set(image_rom_dependency "${RAGE_DECOMP_ROM}")
    endif()
endif()
add_custom_command(OUTPUT "${boot_generated}/image.c" "${boot_generated}/image.ld"
        "${boot_generated}/image.bin" "${boot_generated}/image.json"
    COMMAND ${CMAKE_COMMAND} -E env ${rage_boot_env} "${RAGE_IMAGE_BUILD}"
        --manifest "${decomp_manifest}" --source "${game_source_dir}"
        --objects "${boot_generated}/image-objects.txt"
        --linked "${all_dir}/linked-all.txt" --output "${boot_generated}" ${image_rom_args}
    DEPENDS ${image_objects} ${boot_objects} "${all_dir}/linked-all.txt" "${decomp_manifest}" "${RAGE_IMAGE_BUILD}"
        "${game_source_dir}/layout.json" "${game_source_dir}/versions/us-rev1/aliases.txt" ${image_rom_dependency} ${audio_release_rules}
        "${game_source_dir}/versions/us-rev1/symbol_addrs.txt"
    VERBATIM)
# The archive of the plan's compiled units, the member lists, and the manifest with every name nothing defines routed.
set(all_archive "${all_dir}/libdecomp_all.a")
add_custom_command(OUTPUT "${all_archive}" "${all_dir}/members.txt" "${all_dir}/linked-all.txt"
    COMMAND sh "${decomp_adapter}/archive.sh" "${CMAKE_AR}" "${CMAKE_RANLIB}"
        "${all_dir}/archive-plan.txt" "${CMAKE_CURRENT_BINARY_DIR}/decomp"
        "${boot_generated}/linked-objects.txt" "${all_archive}"
        "${all_dir}/members.txt" "${all_dir}/linked-all.txt"
    DEPENDS ${archive_objects} ${boot_objects} "${all_dir}/archive-plan.txt" "${decomp_adapter}/archive.sh"
        "${boot_generated}/linked-objects.txt"
    VERBATIM)
set(autogen_libs n64compat)
if(TARGET rw_renderer)
    list(APPEND autogen_libs rw_renderer)
    set(renderer_autogen_dependency "$<TARGET_FILE:rw_renderer>")
endif()
if(RAGE_NATIVE_RELEASE_AUDIO)
    list(APPEND autogen_libs rage_release_audio)
    if(RAGE_NO_SDK_AUDIO)
        # The provider archive refers back to original decoder and arena routines.
        # Seed reachability from those undefined symbols during manifest generation.
        set(release_audio_autogen_arg --provider "$<TARGET_FILE:rage_release_audio>")
    endif()
    set(release_audio_dependency "$<TARGET_FILE:rage_release_audio>")
endif()
set(autogen_lib_files)
foreach(lib IN LISTS autogen_libs)
    list(APPEND autogen_lib_files "$<TARGET_FILE:${lib}>")
endforeach()
# Some pinned symbols share names with compiler helpers. Leave these to the target runtime.
set(runtime_arg)
set(runtime_arch)
if(RAGE_N64COMPAT_M32)
    set(runtime_arch -m32)
endif()
if(WIN32 AND CMAKE_C_COMPILER_TARGET)
    # The mingw-w64 libgcc, not the build host's: what it lacks stays with the game archive.
    separate_arguments(runtime_target_flags NATIVE_COMMAND "${CMAKE_C_FLAGS}")
    list(PREPEND runtime_arch "--target=${CMAKE_C_COMPILER_TARGET}" ${runtime_target_flags})
endif()
execute_process(COMMAND "${CMAKE_C_COMPILER}" ${runtime_arch} -print-file-name=libgcc.a
    OUTPUT_VARIABLE runtime_archive OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(IS_ABSOLUTE "${runtime_archive}" AND EXISTS "${runtime_archive}")
    set(runtime_arg --runtime "${runtime_archive}")
endif()
add_custom_command(OUTPUT "${effective_manifest}" "${boot_generated}/autodata.c"
    COMMAND ${CMAKE_COMMAND} -E env ${rage_boot_env} "${RAGE_IMAGE_SELECT}" autogen --shim "${N64C_SHIM_DIR}"
        --source "${game_source_dir}" --manifest "${decomp_manifest}" --boot "${boot_generated}"
        ${runtime_arg} --plan "${all_dir}/archive-plan.txt"
        --members "${all_dir}/members.txt" --output "${effective_manifest}" ${release_audio_autogen_arg} --libs ${autogen_lib_files}
    DEPENDS "${all_archive}" "${boot_generated}/image.c" "${boot_generated}/image.ld"
        "${boot_generated}/image.json" "${decomp_manifest}" "${RAGE_IMAGE_SELECT}"
        "${decomp_adapter}/shim-bindings.txt"
        $<TARGET_FILE:n64compat> ${renderer_autogen_dependency} ${release_audio_dependency}
    VERBATIM)
# The game executable: the original C behind the install check and first-run flow (decomp/game_main.c). Graphics
# tasks render through Fast3D (cmake/fast3d.cmake); its shader archive sits beside the binary.
if(RAGE_DECOMP_TRACE)
    # The census resolves its trace functions by name in the running image's own symbol table (no dynamic exports,
    # so --gc-sections still drops code the boot never reaches).
    set(trace_generated "${CMAKE_CURRENT_BINARY_DIR}/decomp-trace")
    file(GLOB_RECURSE trace_sources CONFIGURE_DEPENDS
        "${N64C_SHIM_DIR}/n64c_*.c" "${N64C_SHIM_DIR}/n64c_*.h"
        "${PROJECT_SOURCE_DIR}/code/ui/n64c_*.c" "${PROJECT_SOURCE_DIR}/code/ui/n64c_*.h")
    add_custom_command(OUTPUT "${trace_generated}/trace_table.c"
        COMMAND "${RAGE_IMAGE_SELECT}" trace "${decomp_adapter}/boot-trace.tsv"
            "${effective_manifest}" "${game_source_dir}" "${trace_generated}"
            "${decomp_port}/sched_glue.c" ${trace_sources}
        DEPENDS "${effective_manifest}" "${RAGE_IMAGE_SELECT}" "${decomp_adapter}/boot-trace.tsv"
            "${decomp_port}/sched_glue.c" ${trace_sources}
            "${game_source_dir}/versions/us-rev1/symbol_addrs.txt"
        VERBATIM)
endif()
# The program image sits above every guest virtual page the TLB can map (0x10000..image base).
set(RAGE_WIN_IMAGE_BASE 0x10000000 CACHE STRING "Windows: image base of the game executable (above the guest's TLB pages)")
function(rage_game target install)
    # Keep the pinned shim read-only; its existing main is called after common config startup.
    set_source_files_properties("${decomp_adapter}/game_main.c" PROPERTIES COMPILE_DEFINITIONS "main=n64c_game_main")
    if(ANDROID) # the game is the app's native library: the SDL activity loads it and calls the app's main()
        add_library(${target} SHARED ${boot_objects} "${boot_generated}/autodata.c" "${boot_generated}/bindings.c" "${boot_generated}/image.c"
            "${boot_generated}/bindings.ld" "${decomp_adapter}/game_main.c" "${decomp_port}/sched_glue.c"
            "${decomp_adapter}/frame.c" "${decomp_adapter}/missing.c")
        # The shim's boot main() is the game's entry on desktop; here the app's main() calls it.
        set_source_files_properties("${decomp_port}/game_entry.c" PROPERTIES COMPILE_DEFINITIONS "main=rage_game_main")
        # The generated data image is one asm block of incbin/.long lines: longer than the 64 KiB literal ISO C promises.
        set_source_files_properties("${boot_generated}/image.c" PROPERTIES COMPILE_OPTIONS "-Wno-overlength-strings")
    else()
        add_executable(${target} ${boot_objects} "${boot_generated}/autodata.c" "${boot_generated}/bindings.c" "${boot_generated}/image.c"
            "${boot_generated}/bindings.ld" "${decomp_adapter}/game_main.c" "${decomp_port}/sched_glue.c"
            "${decomp_adapter}/frame.c" "${decomp_adapter}/missing.c")
    endif()
    target_sources(${target} PRIVATE "${decomp_port}/game_entry.c" "${decomp_port}/match_bridge.c"
        "${decomp_port}/console_input.c" "${PROJECT_SOURCE_DIR}/code/ui/n64c_console.c")
    # The frame loop's test rig and the function replay of the debug flavour (n64c_debug.h), or their empty stand-ins. The
    # harness variant's rig is the scenario harness itself (code/sys/n64/harness/harness.h), with no function replay.
    if("HARNESS" IN_LIST ARGN)
        set(harness_dir "${PROJECT_SOURCE_DIR}/code/sys/n64/harness")
        target_sources(${target} PRIVATE "${harness_dir}/harness.c" "${harness_dir}/harness_catalog.c"
            "${harness_dir}/harness_script.c" "${harness_dir}/harness_stats.c" "${decomp_adapter}/replay_boot_off.c")
        # What the native renderer drew last and the size of its target, for the harness's report.
        target_sources(${target} PRIVATE "${harness_dir}/native_shadow_host.c")
        if(WIN32)
            target_link_libraries(${target} PRIVATE psapi)
        endif()
    elseif(RAGE_DEBUG_SWITCHES)
        target_sources(${target} PRIVATE "${decomp_adapter}/frame_rig.c" "${decomp_adapter}/replay.c"
            "${decomp_adapter}/replay_boot.c")
    else()
        target_sources(${target} PRIVATE "${decomp_adapter}/frame_rig_off.c" "${decomp_adapter}/replay_boot_off.c")
    endif()
    if(NOT "HARNESS" IN_LIST ARGN)
        target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code/sys/n64/harness/harness_off.c")
    endif()
    target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code/sys/n64/resolution_settings.c"
        "${PROJECT_SOURCE_DIR}/code/sys/n64/update_check.c" "${PROJECT_SOURCE_DIR}/code/sys/n64/update_http.c")
    target_link_libraries(${target} PRIVATE rw_native_settings rw_crash rw_cpu_budget)
    if(WIN32)
        target_link_libraries(${target} PRIVATE ws2_32) # the update check's plain socket HTTP
    endif()
    if(RAGE_NO_SDK_AUDIO)
        target_compile_definitions(${target} PRIVATE RAGE_NO_SDK_AUDIO=1)
    endif()
    if(NOT ANDROID AND CMAKE_C_COMPILER_ID MATCHES "^(GNU|Clang)$" AND (RAGE_NO_SDK_AUDIO OR RAGE_DECOMP_LINK_MAP))
        target_link_options(${target} PRIVATE "LINKER:-Map,${CMAKE_CURRENT_BINARY_DIR}/${target}.map")
    endif()
    if(RAGE_NATIVE_RELEASE_AUDIO)
        target_compile_definitions(${target} PRIVATE RAGE_NATIVE_RELEASE_AUDIO=1)
        if(NOT RAGE_NO_SDK_AUDIO)
            target_link_libraries(${target} PRIVATE rage_release_audio)
            foreach(symbol Audiomgr_InitializeAudioWorker alSynNew alSynDelete alSynAddPlayer alSynAllocVoice
                alSynStartVoice alSynStartVoiceParams alSynStopVoice alSynFreeVoice
                alSynSetVol alSynSetPitch alSynSetPan alSynSetFXMix alSynSetPriority)
                target_link_options(${target} PRIVATE "LINKER:--wrap=${symbol}")
            endforeach()
        endif()
    endif()
    if(RAGE_N64COMPAT_ONLY)
        if(NOT TARGET rw_native_platform)
            target_link_libraries(${target} PRIVATE rw_n64_platform)
        endif()
    elseif(NOT ANDROID) # Android's shell adds its platform sources directly to main.
        target_link_libraries(${target} PRIVATE rw_platform)
    endif()
    if(RAGE_DECOMP_TRACE)
        target_sources(${target} PRIVATE "${decomp_adapter}/trace.c" "${decomp_adapter}/runon.c"
            "${trace_generated}/trace_table.c")
        target_compile_definitions(${target} PRIVATE RAGE_DECOMP_TRACE=1)
        set_source_files_properties("${decomp_port}/sched_glue.c" PROPERTIES
            COMPILE_OPTIONS "-finstrument-functions;-fno-omit-frame-pointer")
        target_link_libraries(${target} PRIVATE ${CMAKE_DL_LIBS} pthread)
    endif()
    target_compile_definitions(${target} PRIVATE N64C_NATIVE_BINDING_TAKE=1)
    target_link_libraries(${target} PRIVATE rage_mods)
    # This part shares the archive types and helpers in native_options.c.
    set(native_page_parts "${PROJECT_SOURCE_DIR}/code/ui/native_options_game.c")
    set_source_files_properties(${native_page_parts} PROPERTIES HEADER_FILE_ONLY TRUE)
    target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code/ui/native_options.c"
        "${PROJECT_SOURCE_DIR}/code/ui/native_options_rows.h" "${PROJECT_SOURCE_DIR}/code/ui/native_options_video_adv.c"
        "${PROJECT_SOURCE_DIR}/code/ui/native_options_sound.c" ${native_page_parts}
        "${decomp_port}/quick_match.c" "${decomp_port}/quick_match.h")
    # The game layer's part of the debug flavour: the unit that reads the switches, or its empty stand-in.
    if(RAGE_DEBUG_SWITCHES)
        target_sources(${target} PRIVATE "${decomp_port}/debug_boot.c")
    else()
        target_sources(${target} PRIVATE "${decomp_port}/debug_boot_off.c")
    endif()
    if(RAGE_DECOMP_COVERAGE)
        target_sources(${target} PRIVATE "${decomp_adapter}/coverage.c")
        target_link_options(${target} PRIVATE --coverage -Wl,--wrap=_Exit,--wrap=_exit,--wrap=abort)
    endif()
    target_include_directories(${target} PRIVATE "${decomp_adapter}" "${decomp_port}" "${CMAKE_CURRENT_SOURCE_DIR}/code"
        "${CMAKE_CURRENT_SOURCE_DIR}")
    # Original calls to the 64-bit division helpers of the compiler runtime bind to static host libgcc
    # (the shared libgcc_s of a C++ link does not export all of them).
    # The archive follows the closure objects and precedes the platform libraries its members call.
    # The native host (render/native_host.h) runs on the platform's window, input and video: rw_native_platform on the
    # desktop, and on Android the shell's own Sys sources (packaging/android/android.cmake).
    set(native_platform)
    if(TARGET rw_native_platform)
        set(native_platform rw_native_platform)
    endif()
    if(RAGE_NO_SDK_AUDIO)
        if(ANDROID)
            target_link_libraries(${target} PRIVATE ${install}
                "-Wl,--start-group" "${all_archive}" rage_release_audio "-Wl,--end-group"
                n64compat)
        else()
            target_link_libraries(${target} PRIVATE ${install}
                "-Wl,--start-group" "${all_archive}" rage_release_audio "-Wl,--end-group"
                n64compat ${native_platform} gcc)
        endif()
    elseif(ANDROID)
        target_link_libraries(${target} PRIVATE ${install} "${all_archive}" n64compat)
    else()
        target_link_libraries(${target} PRIVATE ${install} "${all_archive}" n64compat ${native_platform} gcc)
    endif()
    if(TARGET rw_renderer)
        target_link_libraries(${target} PRIVATE rw_renderer)
    endif()
    target_compile_options(${target} PRIVATE -ffunction-sections -fdata-sections)
    rage_profile_attach(${target})
    if(RAGE_DECOMP_UBSAN)
        # UBSan reports go to stderr as "file:line:col: runtime error: ..." (UBSAN_OPTIONS=print_stacktrace=1 adds the stack).
        target_link_options(${target} PRIVATE -fsanitize=undefined,bounds)
    endif()
    if(RAGE_DECOMP_SANITIZE)
        target_compile_options(${target} PRIVATE ${decomp_san_flags})
        target_link_options(${target} PRIVATE -fsanitize=address,undefined,bounds)
    endif()
    if(RAGE_GUEST_TRAP_FLAGS)
        target_compile_options(${target} PRIVATE ${RAGE_GUEST_TRAP_FLAGS})
    endif()
    if(ANDROID)
        if(CMAKE_SIZEOF_VOID_P EQUAL 8 AND (ANDROID_ABI STREQUAL "x86_64" OR CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$"))
            target_compile_options(${target} PRIVATE -mno-implicit-float)
        endif()
        # The link scripts define the guest's data at absolute addresses; in a shared library those symbols must be
        # hidden so they are bound at link time (cmake/android_hide_abs.cmake). Aliases of functions stay relocatable.
        set(android_bindings_ld "${CMAKE_CURRENT_BINARY_DIR}/decomp-boot/android/bindings.ld")
        set(android_image_ld "${CMAKE_CURRENT_BINARY_DIR}/decomp-boot/android/image.ld")
        add_custom_command(OUTPUT "${android_bindings_ld}" "${android_image_ld}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/decomp-boot/android"
            COMMAND "${CMAKE_COMMAND}" "-DINPUT=${boot_generated}/bindings.ld" "-DOUTPUT=${android_bindings_ld}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/android_hide_abs.cmake"
            COMMAND "${CMAKE_COMMAND}" "-DINPUT=${boot_generated}/image.ld" "-DOUTPUT=${android_image_ld}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/android_hide_abs.cmake"
            DEPENDS "${boot_generated}/bindings.ld" "${boot_generated}/image.ld"
                "${CMAKE_CURRENT_SOURCE_DIR}/cmake/android_hide_abs.cmake" VERBATIM)
        target_sources(${target} PRIVATE "${android_bindings_ld}" "${android_image_ld}")
        target_link_options(${target} PRIVATE -Wl,--gc-sections
            "-Wl,-T,${android_bindings_ld}" "-Wl,-T,${android_image_ld}")
    elseif(WIN32)
        # Windows (mingw-w64): a fixed, non-relocated image above the guest's virtual pages (the shim maps guest TLB
        # pages below the image, os/os_win32.c), the GUI subsystem (stderr goes to the log file), and the same
        # absolute-symbol scripts.
        set(win_link_arch_flags)
        if(CMAKE_SIZEOF_VOID_P EQUAL 4)
            # Keep 32-bit Windows stack compact so low guest TLB zones (0x00400000, 0x00800000) stay clear.
            list(APPEND win_link_arch_flags -Wl,--large-address-aware -Wl,--stack,0x40000)
        else()
            # 64-bit Windows needs a 1 MiB stack for Win32/COM dialogs while staying strictly below 0x00400000.
            list(APPEND win_link_arch_flags -Wl,--disable-high-entropy-va -Wl,--stack,0x100000)
        endif()
        target_link_options(${target} PRIVATE -static -static-libstdc++ -static-libgcc -mwindows -Wl,--gc-sections
            -Wl,--image-base=${RAGE_WIN_IMAGE_BASE} ${win_link_arch_flags} -Wl,--disable-dynamicbase)
        if(RAGE_LINKER_LLD)
            # lld in MinGW mode has no linker scripts: the absolute symbols and aliases of the scripts are assembled into
            # COFF objects (cmake/ld_to_defsym.cmake) that join the link.
            set(win_symbol_prefix)
            if(CMAKE_SIZEOF_VOID_P EQUAL 4)
                set(win_symbol_prefix "_")
            endif()
            set(win_symbol_dir "${CMAKE_CURRENT_BINARY_DIR}/decomp-boot/win")
            set(win_symbol_objects)
            foreach(script bindings image)
                set(win_symbol_object "${win_symbol_dir}/${script}.o")
                add_custom_command(OUTPUT "${win_symbol_object}"
                    COMMAND ${CMAKE_COMMAND} -E make_directory "${win_symbol_dir}"
                    COMMAND "${CMAKE_COMMAND}" "-DINPUT=${boot_generated}/${script}.ld"
                        "-DOUTPUT=${win_symbol_dir}/${script}.s" "-DPREFIX=${win_symbol_prefix}"
                        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ld_to_defsym.cmake"
                    COMMAND "${CMAKE_C_COMPILER}" "--target=${CMAKE_C_COMPILER_TARGET}" -c
                        "${win_symbol_dir}/${script}.s" -o "${win_symbol_object}"
                    DEPENDS "${boot_generated}/${script}.ld" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ld_to_defsym.cmake"
                    VERBATIM)
                set_source_files_properties("${win_symbol_object}" PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
                list(APPEND win_symbol_objects "${win_symbol_object}")
            endforeach()
            target_sources(${target} PRIVATE ${win_symbol_objects})
        else()
            target_link_options(${target} PRIVATE
                "-Wl,-T,${boot_generated}/bindings.ld" "-Wl,-T,${boot_generated}/image.ld")
        endif()
    else()
        set(linux_link_base)
        if(CMAKE_SIZEOF_VOID_P EQUAL 8)
            # The image starts at the classic i386 base. The flag is the one the linker takes (cmake/linker.cmake).
            list(APPEND linux_link_base ${RAGE_IMAGE_BASE_LINK_FLAG})
        endif()
        target_link_options(${target} PRIVATE -no-pie ${linux_link_base} -Wl,--gc-sections -static-libstdc++ -static-libgcc -Wl,--disable-new-dtags
            "-Wl,-T,${boot_generated}/bindings.ld" "-Wl,-T,${boot_generated}/image.ld")
    endif()
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${all_archive}" "${boot_generated}/bindings.ld"
        "${boot_generated}/image.ld")
    # Bundled libraries (cmake/package.cmake) sit in lib/ beside the executable. DT_RPATH (not RUNPATH) also
    # serves their own dependencies.
    set_target_properties(${target} PROPERTIES INSTALL_RPATH "$ORIGIN/lib" BUILD_WITH_INSTALL_RPATH ON)
endfunction()
if(ANDROID)
    rage_game(main rage_install)
    return() # no package, tests or install-test flavour on Android (packaging/android/android.cmake adds the app shell)
endif()
rage_game(ragewars rage_install)
# Windows: Shimmy's asInvoker manifest (ComCtl32 v6, PerMonitorV2, long paths, UTF-8), version and the M icon.
# The version identity is the package version of the build (the release tag's version, or <version>+<count>.g<sha7>),
# so the exe of release 1.0.18 reads 1.0.18.0 and not the project version of the source tree.
set(RAGE_WIN_VERSION "${RAGE_VERSION}")
if(WIN32)
    include("${CMAKE_CURRENT_LIST_DIR}/package_version.cmake")
    rage_package_version(RAGE_WIN_VERSION "${RAGE_VERSION}" "${CMAKE_CURRENT_SOURCE_DIR}" "${RAGE_PACKAGE_VERSION}")
endif()
shimmy_add_win32_manifest_and_icon(TARGET ragewars TITLE "${RAGE_PRODUCT}" VERSION "${RAGE_WIN_VERSION}"
    ICON_ICO "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/monkeywars-installer.ico")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND BUILD_TESTING)
    add_executable(n64c_test_boot_input
        "${PROJECT_SOURCE_DIR}/tests/install/test_boot_input.c"
        "${PROJECT_SOURCE_DIR}/tests/install/boot_input_settings.c"
        "${CMAKE_CURRENT_BINARY_DIR}/decomp/src/ENGINE/SETN64/SETN64_DRAWMODE4BACKDROP.c.o"
        "${CMAKE_CURRENT_BINARY_DIR}/decomp/src/ENGINE/SETN64/SETN64_UPDATEGAMEMODE.c.o")
    target_include_directories(n64c_test_boot_input PRIVATE "${game_source_dir}/include")
    target_link_libraries(n64c_test_boot_input PRIVATE n64compat)
    if(TARGET rw_renderer)
        target_link_libraries(n64c_test_boot_input PRIVATE rw_renderer)
    endif()
    target_compile_options(n64c_test_boot_input PRIVATE -Wall -Wextra -Werror)
    target_link_options(n64c_test_boot_input PRIVATE "LINKER:--gc-sections")
    add_test(NAME n64c_boot_input COMMAND n64c_test_boot_input)
    set_tests_properties(n64c_boot_input PROPERTIES LABELS unit)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND BUILD_TESTING
   AND NOT RAGE_DECOMP_TRACE AND NOT RAGE_DECOMP_COVERAGE)
    add_executable(n64c_test_frag_tag_score
        "${PROJECT_SOURCE_DIR}/tests/install/test_frag_tag_score.c"
        "${CMAKE_CURRENT_BINARY_DIR}/decomp/src/AI/PLAYERAI/PLAYER_UPDATEFRAGTAGSELECTION.c.o")
    target_include_directories(n64c_test_frag_tag_score PRIVATE "${game_source_dir}/include")
    target_link_options(n64c_test_frag_tag_score PRIVATE "LINKER:--gc-sections")
    add_test(NAME n64c_frag_tag_score COMMAND n64c_test_frag_tag_score)
    set_tests_properties(n64c_frag_tag_score PROPERTIES LABELS unit)
endif()
# MonkeyWars Setup of each desktop platform: Shimmy's installer (shimmy_installer_main) with the N64 ROM callbacks of
# packaging/native/inst_shimmy.c, and the clean game, its shader archive and its default settings embedded. Hosted as
# MonkeyWars-<ver>-linux-<arch>.run (packaging/linux/cpack-installer.cmake) and MonkeyWars-<ver>-windows-x86_64.exe
# (tools/ci/windows-x64.sh).
if(CMAKE_SYSTEM_NAME MATCHES "^(Linux|Windows)$")
    set(setup_payload_in "${CMAKE_CURRENT_BINARY_DIR}/setup_payload.c.in")
    set(setup_payload "${CMAKE_CURRENT_BINARY_DIR}/setup_payload.c")
    set(setup_defaults "${CMAKE_CURRENT_SOURCE_DIR}/packaging/linux/default.cfg")
    # PE/COFF keeps read-only data in .rdata and lacks .pushsection/.popsection; ELF uses .pushsection .rodata.
    if(WIN32)
        set(setup_section_begin ".section .rdata,\\\"dr\\\"")
        set(setup_section_end ".text")
    else()
        set(setup_section_begin ".pushsection .rodata")
        set(setup_section_end ".popsection")
    endif()
    set(setup_blobs "game=$<TARGET_FILE:ragewars>" "defaults=${setup_defaults}")
    # x86_64 Windows: Mesa's software OpenGL (shim/cmake/fast3d_win_deps.cmake), laid by Setup in the software folder
    # and copied there beside the built game, so a build tree runs the same fallback as an install.
    get_property(setup_software_gl GLOBAL PROPERTY RAGE_SOFTWARE_GL_DIR)
    set(setup_software_files)
    if(WIN32 AND setup_software_gl)
        list(APPEND setup_blobs "software_gl=${setup_software_gl}/opengl32.dll"
            "software_driver=${setup_software_gl}/libgallium_wgl.dll")
        set(setup_software_files "${setup_software_gl}/opengl32.dll" "${setup_software_gl}/libgallium_wgl.dll")
        add_custom_command(TARGET ragewars POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ragewars>/software"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${setup_software_files} "$<TARGET_FILE_DIR:ragewars>/software"
            VERBATIM)
    endif()
    set(setup_asm "${setup_section_begin}\\n")
    foreach(blob IN LISTS setup_blobs)
        string(REGEX MATCH "^([a-z_]+)=(.*)$" unused "${blob}")
        string(APPEND setup_asm ".globl rage_setup_${CMAKE_MATCH_1},rage_setup_${CMAKE_MATCH_1}_end\\n"
            "rage_setup_${CMAKE_MATCH_1}:\\n.incbin \\\"${CMAKE_MATCH_2}\\\"\\nrage_setup_${CMAKE_MATCH_1}_end:\\n")
    endforeach()
    string(APPEND setup_asm "${setup_section_end}\\n")
    file(GENERATE OUTPUT "${setup_payload_in}"
        CONTENT "extern const unsigned char rage_setup_game[];\n__asm__(\"${setup_asm}\");\n")
    add_custom_command(OUTPUT "${setup_payload}"
        COMMAND ${CMAKE_COMMAND} -E copy "${setup_payload_in}" "${setup_payload}"
        DEPENDS ragewars "$<TARGET_FILE:ragewars>" "${setup_defaults}" "${setup_payload_in}"
            ${setup_software_files}
        VERBATIM)
    add_executable(MonkeyWarsInstaller "${PROJECT_SOURCE_DIR}/packaging/native/inst_setup.c" "${setup_payload}")
    target_link_libraries(MonkeyWarsInstaller PRIVATE rage_install)
    if(setup_software_files)
        target_compile_definitions(MonkeyWarsInstaller PRIVATE RAGE_SETUP_SOFTWARE_GL=1)
    endif()
    rw_warnings(MonkeyWarsInstaller)
    if(WIN32)
        target_link_options(MonkeyWarsInstaller PRIVATE -static -static-libgcc -mwindows)
    endif()
    shimmy_add_win32_manifest_and_icon(TARGET MonkeyWarsInstaller TITLE "${RAGE_PRODUCT} Setup" VERSION "${RAGE_WIN_VERSION}"
        ICON_ICO "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/monkeywars-installer.ico")
endif()

if(RAGE_INSTALL_TEST)
    # The same game with the fixture dump rows and test hooks; never installed or packaged.
    rage_game(ragewars_install_test rage_install_test)
endif()
if(BUILD_TESTING AND NOT ANDROID)
    # The same game driven by the scenario harness (code/sys/n64/harness): attract demos, split screen matches and menu
    # walks on scripted pads, with frame times. Never installed or packaged.
    rage_game(ragewars_harness rage_install HARNESS)
endif()
include(cmake/package.cmake)

set(RAGE_DECOMP_ROM "" CACHE FILEPATH "Optional user ROM for local image checks")
if(BUILD_TESTING)
    # Every cartridge code word in the original data is a relocation to its native function in the image.
    # The SDK-free image must omit the retired sequence player callbacks, whose container is also on the release SDK deny list.
    set(code_words_audio_args)
    if(RAGE_NO_SDK_AUDIO)
        set(code_words_audio_args --absent-container g_SeqplayerEncodedWordsBlock1)
    endif()
    add_test(NAME code_words COMMAND "${RAGE_CODEWORDS}" check
        --table "${decomp_adapter}/code-words.tsv" --exempt "${decomp_adapter}/code-words-exempt.tsv"
        --image "${boot_generated}" --source "${game_source_dir}" --port-exe "$<TARGET_FILE:ragewars>"
        ${code_words_audio_args})
    set_tests_properties(code_words PROPERTIES LABELS image)
endif()
if(BUILD_TESTING AND NOT WIN32 AND NOT APPLE)
    # Original units against stubbed stream and cache calls, compiled as the game compiles them (i386 gnu89, the
    # decomp preprocessing): the archive loader's palette transparency test and the pixel format hooks read the
    # cartridge's byte order (D1 regression slice, the w3b record's poll-5429 TLUTs). --gc-sections drops every
    # function of the two units the slice does not reach, and their references with them.
    set(decomp_unit_test_arch)
    if(RAGE_N64COMPAT_M32)
        set(decomp_unit_test_arch -m32)
    endif()
    set(frontend_palette_units "${game_source_dir}/src/FRONTEND/NODE/NODE_GETIMAGETEXTURE.c"
        "${game_source_dir}/src/FRONTEND/IMAGE/FRONTEND_READSOURCEPIXELCOLOR.c")
    add_executable(rage_test_frontend_palette "${PROJECT_SOURCE_DIR}/tests/test_frontend_palette.c" ${frontend_palette_units})
    set_source_files_properties(${frontend_palette_units} TARGET_DIRECTORY rage_test_frontend_palette PROPERTIES
        COMPILE_OPTIONS "${decomp_flags};${decomp_preprocess};-w")
    target_compile_options(rage_test_frontend_palette PRIVATE ${decomp_unit_test_arch})
    target_link_options(rage_test_frontend_palette PRIVATE ${decomp_unit_test_arch} -Wl,--gc-sections)
    add_test(NAME frontend_palette COMMAND rage_test_frontend_palette)
    set_tests_properties(frontend_palette PROPERTIES LABELS image TIMEOUT 10)
    if(NOT RAGE_N64COMPAT_M32)
        set(mobile_units "${game_source_dir}/src/ENGINE/GRAPHU64/GRAPHU64_PACKFIXEDMATRIX.c"
            "${game_source_dir}/src/ENGINE/INSTANCE/GOBJINST/GOBJINST_PACKAFFINEMATRIXWORDS.c"
            "${game_source_dir}/src/ENGINE/INSTANCE/GOBJINST/GOBJINST_BUILDACTORPOSE.c"
            "${game_source_dir}/src/CAMERA/CAMERA/CAMERA.c"
            "${game_source_dir}/src/FRONTEND/WIDGET/WIDGET_DRAWTEXTWIDGET.c")
        add_executable(rage_test_mobile_render "${PROJECT_SOURCE_DIR}/tests/test_mobile_render.c" ${mobile_units})
        set_source_files_properties(${mobile_units} TARGET_DIRECTORY rage_test_mobile_render PROPERTIES
            COMPILE_OPTIONS "${decomp_flags};${decomp_preprocess};-w")
        target_include_directories(rage_test_mobile_render PRIVATE "${N64C_SHIM_DIR}" "${N64C_SHIM_DIR}/boot")
        target_compile_options(rage_test_mobile_render PRIVATE -idirafter "${game_source_dir}/include" ${RAGE_GUEST_TRAP_FLAGS})
        target_compile_definitions(rage_test_mobile_render PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C F3DEX_GBI_2)
        target_link_libraries(rage_test_mobile_render PRIVATE n64compat m)
        if(TARGET rw_renderer)
            target_link_libraries(rage_test_mobile_render PRIVATE rw_renderer)
        endif()
        target_link_options(rage_test_mobile_render PRIVATE -Wl,--gc-sections)
        add_test(NAME mobile_render COMMAND rage_test_mobile_render)
        set_tests_properties(mobile_render PROPERTIES LABELS unit)
    endif()
    set(dialog_sample_unit "${game_source_dir}/src/DATA/OVERLAYS/SEVEN/CONSTANTS/G_AUDIOPITCHRATIOCURVE.c")
    add_executable(n64c_test_dialog_sample "${PROJECT_SOURCE_DIR}/tests/test_dialog_sample.c" ${dialog_sample_unit})
    set_source_files_properties(${dialog_sample_unit} TARGET_DIRECTORY n64c_test_dialog_sample PROPERTIES
        COMPILE_OPTIONS "${decomp_flags};${decomp_preprocess};-w")
    target_compile_options(n64c_test_dialog_sample PRIVATE ${decomp_unit_test_arch})
    target_link_options(n64c_test_dialog_sample PRIVATE ${decomp_unit_test_arch})
    add_test(NAME n64c_dialog_sample COMMAND n64c_test_dialog_sample)
    set_tests_properties(n64c_dialog_sample PROPERTIES LABELS "image;unit" TIMEOUT 10)
    # wave 6 slice: Rumble_ExpandMeshMaterial never writes reserved7 (+7) and the port leaves it as the host block holds it.
    set(mesh_material_units "${game_source_dir}/src/ENGINE/MATTABLE/MATTABLE.c")
    add_executable(rage_test_mesh_material "${PROJECT_SOURCE_DIR}/tests/test_mesh_material.c" ${mesh_material_units})
    set_source_files_properties(${mesh_material_units} TARGET_DIRECTORY rage_test_mesh_material PROPERTIES
        COMPILE_OPTIONS "${decomp_flags};${decomp_preprocess};-w")
    target_compile_options(rage_test_mesh_material PRIVATE ${decomp_unit_test_arch})
    target_link_options(rage_test_mesh_material PRIVATE ${decomp_unit_test_arch} -Wl,--gc-sections)
    add_test(NAME mesh_material COMMAND rage_test_mesh_material)
    set_tests_properties(mesh_material PROPERTIES LABELS image TIMEOUT 10)
    # wave 6 R1 slice: Scene_UpdateStaticEventInstances advances its phase by g_frameElapsedTime (0.5 at boot), not 1.0.
    set(static_event_phase_units "${game_source_dir}/src/ENGINE/SCENE/SCENE_FINDTRACKEDACTORS.c")
    add_executable(rage_test_static_event_phase "${PROJECT_SOURCE_DIR}/tests/test_static_event_phase.c" ${static_event_phase_units})
    set_source_files_properties(${static_event_phase_units} TARGET_DIRECTORY rage_test_static_event_phase PROPERTIES
        COMPILE_OPTIONS "${decomp_flags};${decomp_preprocess};-w")
    target_compile_options(rage_test_static_event_phase PRIVATE ${decomp_unit_test_arch})
    target_link_options(rage_test_static_event_phase PRIVATE ${decomp_unit_test_arch} -Wl,--gc-sections)
    add_test(NAME static_event_phase COMMAND rage_test_static_event_phase)
    set_tests_properties(static_event_phase PROPERTIES LABELS image TIMEOUT 10)
    # Results_MarkLinkedTrialsAvailable hands the trial entry index to Achieve_CopyPreset as it is.
    set(trial_marklinked_units "${game_source_dir}/src/FRONTEND/RESULTS/RESULTS_MARKLINKEDTRIALSAVAILABLE.c")
    add_executable(rage_test_trial_marklinked "${PROJECT_SOURCE_DIR}/tests/test_trial_marklinked.c" ${trial_marklinked_units})
    set_source_files_properties(${trial_marklinked_units} TARGET_DIRECTORY rage_test_trial_marklinked PROPERTIES
        COMPILE_OPTIONS "${decomp_flags};${decomp_preprocess};-w")
    target_compile_options(rage_test_trial_marklinked PRIVATE ${decomp_unit_test_arch})
    target_link_options(rage_test_trial_marklinked PRIVATE ${decomp_unit_test_arch} -Wl,--gc-sections)
    add_test(NAME trial_marklinked COMMAND rage_test_trial_marklinked)
    set_tests_properties(trial_marklinked PROPERTIES LABELS "image;unit" TIMEOUT 10)
    # Results_RefreshTrialCatalogueWidgets sets bit 254 of its unlock bits for a preset byte of 0xFF: the array holds them.
    set(trial_refresh_units "${game_source_dir}/src/FRONTEND/RESULTS/RESULTS_REFRESHTRIALCATALOGUEWIDGETS.c")
    add_executable(rage_test_trial_refresh "${PROJECT_SOURCE_DIR}/tests/test_trial_refresh.c" ${trial_refresh_units})
    set_source_files_properties(${trial_refresh_units} TARGET_DIRECTORY rage_test_trial_refresh PROPERTIES
        COMPILE_OPTIONS "${decomp_flags};${decomp_preprocess};-w")
    target_compile_options(rage_test_trial_refresh PRIVATE ${decomp_unit_test_arch})
    target_link_options(rage_test_trial_refresh PRIVATE ${decomp_unit_test_arch} -Wl,--gc-sections)
    add_test(NAME trial_refresh COMMAND rage_test_trial_refresh)
    set_tests_properties(trial_refresh PROPERTIES LABELS "image;unit" TIMEOUT 10)
    # Closing the Trials catalogue releases the match display Results_CreateResultsOptionsScreen opened, in its modes only.
    set(trial_exit_units
        "${game_source_dir}/src/FRONTEND/RESULTS/CTRIALCATALOGUE_SHOWTRIALOPTIONCHILDREN.c"
        "${game_source_dir}/src/FRONTEND/RESULTS/RESULTS_CREATERESULTSOPTIONSSCREEN.c")
    add_executable(rage_test_trial_exit_teardown "${PROJECT_SOURCE_DIR}/tests/test_trial_exit_teardown.c" ${trial_exit_units})
    set_source_files_properties(${trial_exit_units} TARGET_DIRECTORY rage_test_trial_exit_teardown PROPERTIES
        COMPILE_OPTIONS "${decomp_flags};${decomp_preprocess};-w")
    target_compile_options(rage_test_trial_exit_teardown PRIVATE ${decomp_unit_test_arch})
    target_link_options(rage_test_trial_exit_teardown PRIVATE ${decomp_unit_test_arch} -Wl,--gc-sections)
    add_test(NAME trial_exit_teardown COMMAND rage_test_trial_exit_teardown)
    set_tests_properties(trial_exit_teardown PROPERTIES LABELS "image;unit" TIMEOUT 10)
    set(weapon_particles_units "${game_source_dir}/src/ENGINE/PARTICLE/PARTICLE_UPDATESYSTEM.c")
    add_executable(rage_test_weapon_particles "${PROJECT_SOURCE_DIR}/tests/test_weapon_particles.c" ${weapon_particles_units})
    target_compile_options(rage_test_weapon_particles PRIVATE ${decomp_unit_test_arch} ${decomp_preprocess})
    set_source_files_properties(${weapon_particles_units} TARGET_DIRECTORY rage_test_weapon_particles PROPERTIES
        COMPILE_OPTIONS "${decomp_flags};-w")
    target_link_options(rage_test_weapon_particles PRIVATE ${decomp_unit_test_arch} -Wl,--gc-sections)
    add_test(NAME weapon_particles COMMAND rage_test_weapon_particles)
    set_tests_properties(weapon_particles PROPERTIES LABELS "image;unit" TIMEOUT 10)
    # ESC/B on 1 Player Trials character select leaves the screen.
    set(trial_charselect_esc_units "${game_source_dir}/src/MENU/SELECTION/SELECTION_CANCELCHARACTERCONFIRMATION.c")
    add_executable(rage_test_trial_charselect_esc "${PROJECT_SOURCE_DIR}/tests/test_trial_charselect_esc.c" ${trial_charselect_esc_units})
    target_compile_options(rage_test_trial_charselect_esc PRIVATE ${decomp_unit_test_arch} ${decomp_preprocess})
    set_source_files_properties(${trial_charselect_esc_units} TARGET_DIRECTORY rage_test_trial_charselect_esc PROPERTIES
        COMPILE_OPTIONS "${decomp_flags};-w")
    target_link_options(rage_test_trial_charselect_esc PRIVATE ${decomp_unit_test_arch} -Wl,--gc-sections)
    add_test(NAME trial_charselect_esc COMMAND rage_test_trial_charselect_esc)
    set_tests_properties(trial_charselect_esc PROPERTIES LABELS "image;unit" TIMEOUT 10)
    set(intro_text_units
        "${game_source_dir}/src/ONSCRN/ONSCREEN_DRAWSCALEDMASKEDIMAGE.c"
        "${game_source_dir}/src/ONSCRN/TEXT_DRAWTILEGRID.c"
        "${game_source_dir}/src/ONSCRN/ONSCREEN_DRAWTEXTGLYPHS.c"
        "${game_source_dir}/src/MENU/GFX/RECT/RECT.c")
    add_executable(rage_test_intro_text_subpixel "${PROJECT_SOURCE_DIR}/tests/test_intro_text_subpixel.c" ${intro_text_units})
    target_compile_options(rage_test_intro_text_subpixel PRIVATE ${decomp_unit_test_arch} ${decomp_preprocess} -Wno-incompatible-pointer-types)
    set_source_files_properties(${intro_text_units} TARGET_DIRECTORY rage_test_intro_text_subpixel PROPERTIES
        COMPILE_OPTIONS "${decomp_flags};-w")
    target_link_options(rage_test_intro_text_subpixel PRIVATE ${decomp_unit_test_arch} -Wl,--gc-sections)
    add_test(NAME intro_text_subpixel COMMAND rage_test_intro_text_subpixel)
    set_tests_properties(intro_text_subpixel PROPERTIES LABELS "image;unit" TIMEOUT 10)
    # HUD text spacing: even glyph rectangles and pen positions for kerned narrow glyphs at 4:3 and widescreen scales.
    set(hud_text_spacing_units
        "${game_source_dir}/src/ONSCRN/ONSCREEN_DRAWSCALEDMASKEDIMAGE.c"
        "${game_source_dir}/src/ONSCRN/TEXT_DRAWTILEGRID.c"
        "${game_source_dir}/src/ONSCRN/ONSCREEN_DRAWTEXTGLYPHS.c"
        "${game_source_dir}/src/MENU/PAK/MENU/MENU_CREATEMENUFROMTEMPLATE.c")
    add_executable(rage_test_hud_text_spacing "${PROJECT_SOURCE_DIR}/tests/test_hud_text_spacing.c" ${hud_text_spacing_units})
    target_compile_options(rage_test_hud_text_spacing PRIVATE ${decomp_unit_test_arch} ${decomp_preprocess} -Wno-incompatible-pointer-types)
    set_source_files_properties(${hud_text_spacing_units} TARGET_DIRECTORY rage_test_hud_text_spacing PROPERTIES
        COMPILE_OPTIONS "${decomp_flags};-w")
    target_link_options(rage_test_hud_text_spacing PRIVATE ${decomp_unit_test_arch} -Wl,--gc-sections)
    add_test(NAME hud_text_spacing COMMAND rage_test_hud_text_spacing)
    set_tests_properties(hud_text_spacing PROPERTIES LABELS "image;unit" TIMEOUT 10)
endif()
