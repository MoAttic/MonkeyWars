# SPDX-License-Identifier: GPL-3.0-or-later
# The MonkeyWars executable and its variants. The cartridge game (code/game/src) compiles as plain C sources in rw_game,
# beside the other slice libraries (cmake/slices.cmake). There is no image, no link script and no generated unit.
set(game_source_dir "${PROJECT_SOURCE_DIR}/code/game")
target_include_directories(rw_game PUBLIC "${game_source_dir}/include" "${game_source_dir}")
# The model loader reports its progress to the hang watchdog, whose header includes Shimmy's crash reporter.
target_include_directories(rw_game SYSTEM PRIVATE "$<TARGET_PROPERTY:shimmy,INTERFACE_INCLUDE_DIRECTORIES>")
# The game units are older C than the strict slices, so they take no -Wall. A pointer squeezed through a narrower
# integer (or widened from one) is always an error: a 64-bit address truncated to 32 bits points at garbage. Never add
# -w here: it also silences every -Werror= below (cmake/tools/rw_game_gate.c). GCC names unsequenced access
# sequence-point and reports void pointer casts under the two plain cast flags.
# Each -Wno- names a diagnostic the game units raise today. int-conversion stays off because the data tables fill pointer
# fields with integer words, so an implicit pointer to integer conversion is not refused.
# The -Wno- list stands before the -Werror= flags, because a later flag wins: -Wno-unused-value also holds unused-result.
target_compile_options(rw_game PRIVATE
    -Wno-braced-scalar-init -Wno-compare-distinct-pointer-types -Wno-constant-conversion -Wno-excess-initializers
    -Wno-fortify-source -Wno-incompatible-function-pointer-types -Wno-incompatible-pointer-types -Wno-int-conversion
    -Wno-pointer-sign -Wno-tautological-pointer-compare -Wno-unused-value -Wno-visibility)
target_compile_options(rw_game PRIVATE -Werror=null-dereference -Werror=unused-result
    -Werror=pointer-to-int-cast -Werror=int-to-pointer-cast)
if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
    target_compile_options(rw_game PRIVATE -Werror=sequence-point)
else()
    target_compile_options(rw_game PRIVATE -Werror=unsequenced -Werror=void-pointer-to-int-cast
        -Werror=int-to-void-pointer-cast)
endif()
target_compile_definitions(rw_game PRIVATE ${RAGE_GAME_DEFINITIONS})
# The units that fill the typed handler tables refuse a handler of another family.
set_source_files_properties("${game_source_dir}/src/DATA/NATIVE/dialogs.c" "${game_source_dir}/src/DATA/NATIVE/dispatch.c"
    "${game_source_dir}/src/DATA/NATIVE/game_tables.c" "${game_source_dir}/src/DATA/NATIVE/navigation.c"
    PROPERTIES COMPILE_OPTIONS "-Werror=incompatible-function-pointer-types")

# rage_game(<target>): Windows links statically as a GUI program.
function(rage_game target)
    if(ANDROID) # the game is the app's native library: the SDL activity loads it and calls the app's main()
        add_library(${target} SHARED "${PROJECT_SOURCE_DIR}/code/sys/sys_game_entry.c")
        set_source_files_properties("${PROJECT_SOURCE_DIR}/code/sys/sys_game_entry.c" PROPERTIES
            COMPILE_DEFINITIONS "main=rage_game_main")
    else()
        # The program of the composition root (Sys_Main) is a unit of the executable itself.
        add_executable(${target} "${PROJECT_SOURCE_DIR}/code/sys/sys_game_entry.c")
    endif()
    # Only the shipped game links through ThinLTO. The runner build links native code.
    if(NOT target STREQUAL "monkeywars_runner")
        rage_release_lto(${target})
    endif()
    target_link_libraries(${target} PRIVATE rage_install rw_engine rw_crash_deps)
    rage_safety(${target})
    rage_carries_build_version(${target})
    set_target_properties(${target} PROPERTIES RAGE_LIGHT_FILES ON) # its ROM import lights the levels
    if(WIN32)
        target_link_libraries(${target} PRIVATE psapi) # the scenario runner of rw_input reads the process memory
    endif()
    if(WIN32)
        target_link_libraries(${target} PRIVATE ws2_32) # the update check's plain socket HTTP
    endif()
    if(NOT ANDROID AND CMAKE_C_COMPILER_ID MATCHES "^(GNU|Clang)$")
        target_link_options(${target} PRIVATE "LINKER:-Map,${CMAKE_CURRENT_BINARY_DIR}/${target}.map")
    endif()
    target_compile_definitions(${target} PRIVATE UI_BINDING_TAKE=1)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/code" "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_options(${target} PRIVATE -ffunction-sections -fdata-sections)
    rage_profile_attach(${target})
    if(RAGE_PROFILER)
        rage_profiler_attach(${target})
    endif()
    if(RAGE_SANITIZERS)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    if(ANDROID)
        target_link_options(${target} PRIVATE -Wl,--gc-sections -Wl,--no-undefined)
    elseif(WIN32)
        # Every thread takes this reserve. Direct3D 12's WARP compiles shaders on the game's threads and overflows less
        # than the usual 1 MiB, as do Win32 and COM dialogs.
        set(win_link_arch_flags -Wl,--stack,0x100000)
        if(CMAKE_SIZEOF_VOID_P EQUAL 4)
            list(APPEND win_link_arch_flags -Wl,--large-address-aware)
        endif()
        target_link_options(${target} PRIVATE -static -static-libstdc++ -static-libgcc -mwindows -Wl,--gc-sections
            ${win_link_arch_flags})
    else()
        target_link_options(${target} PRIVATE -no-pie -Wl,--gc-sections -static-libstdc++ -static-libgcc
            -Wl,--disable-new-dtags)
    endif()
    # Bundled libraries (cmake/package.cmake) sit in lib/ beside the executable. DT_RPATH (not RUNPATH) also
    # serves their own dependencies.
    set_target_properties(${target} PROPERTIES INSTALL_RPATH "$ORIGIN/lib" BUILD_WITH_INSTALL_RPATH ON)
endfunction()
# rw_crash_deps carries what the crash reporter of rw_sys needs at link time.
add_library(rw_crash_deps INTERFACE)
target_link_libraries(rw_crash_deps INTERFACE shimmy Threads::Threads)

if(ANDROID)
    rage_game(main)
    return() # no package, tests or install-test flavour on Android (packaging/android/android.cmake adds the app shell)
endif()
rage_game(monkeywars)
# Windows: Shimmy's asInvoker manifest (ComCtl32 v6, PerMonitorV2, long paths, UTF-8), version and the M icon.
# The version identity is the package version of the build (the release tag's version, or <version>+<count>.g<sha7>).
set(RAGE_WIN_VERSION "${RAGE_VERSION}")
if(WIN32)
    include("${CMAKE_CURRENT_LIST_DIR}/package_version.cmake")
    rage_package_version(RAGE_WIN_VERSION win_deb_version "${RAGE_VERSION}" "${CMAKE_CURRENT_SOURCE_DIR}" "${RAGE_PACKAGE_VERSION}")
endif()
shimmy_add_win32_manifest_and_icon(TARGET monkeywars TITLE "${RAGE_PRODUCT}" VERSION "${RAGE_WIN_VERSION}"
    ICON_ICO "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/monkeywars-installer.ico")

# MonkeyWars Setup of each desktop platform: Shimmy's installer (shimmy_installer_main) with the ROM callbacks of
# packaging/native/inst_shimmy.c, and the clean game, its default settings and, on Linux, the dedicated server embedded.
# Hosted as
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
    set(setup_blobs "game=$<TARGET_FILE:monkeywars>" "defaults=${setup_defaults}")
    set(setup_server "")
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux") # the dedicated server of cmake/server.cmake
        list(APPEND setup_blobs "server=$<TARGET_FILE:monkeywars_server>")
        set(setup_server monkeywars_server "$<TARGET_FILE:monkeywars_server>")
    endif()
    # 32-bit PE/COFF spells every C symbol with a leading underscore, so the assembler names carry it too.
    set(setup_prefix "")
    if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 4)
        set(setup_prefix "_")
    endif()
    set(setup_asm "${setup_section_begin}\\n")
    foreach(blob IN LISTS setup_blobs)
        string(REGEX MATCH "^([a-z_]+)=(.*)$" unused "${blob}")
        set(setup_symbol "${setup_prefix}rage_setup_${CMAKE_MATCH_1}")
        string(APPEND setup_asm ".globl ${setup_symbol},${setup_symbol}_end\\n"
            "${setup_symbol}:\\n.incbin \\\"${CMAKE_MATCH_2}\\\"\\n${setup_symbol}_end:\\n")
    endforeach()
    string(APPEND setup_asm "${setup_section_end}\\n")
    file(GENERATE OUTPUT "${setup_payload_in}"
        CONTENT "extern const unsigned char rage_setup_game[];\n__asm__(\"${setup_asm}\");\n")
    add_custom_command(OUTPUT "${setup_payload}"
        COMMAND ${CMAKE_COMMAND} -E copy "${setup_payload_in}" "${setup_payload}"
        DEPENDS monkeywars "$<TARGET_FILE:monkeywars>" ${setup_server} "${setup_defaults}" "${setup_payload_in}"
        VERBATIM)
    add_executable(MonkeyWarsInstaller "${PROJECT_SOURCE_DIR}/packaging/native/inst_setup.c" "${setup_payload}")
    target_link_libraries(MonkeyWarsInstaller PRIVATE rage_install)
    rage_carries_build_version(MonkeyWarsInstaller)
    rage_release_lto(MonkeyWarsInstaller)
    rw_warnings(MonkeyWarsInstaller)
    rage_safety(MonkeyWarsInstaller)
    if(WIN32)
        target_link_options(MonkeyWarsInstaller PRIVATE -static -static-libgcc -mwindows)
    endif()
    shimmy_add_win32_manifest_and_icon(TARGET MonkeyWarsInstaller TITLE "${RAGE_PRODUCT} Setup" VERSION "${RAGE_WIN_VERSION}"
        ICON_ICO "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/monkeywars-installer.ico")
endif()

if(BUILD_TESTING)
    # The same game driven by the scenario runner (code/client): attract demos, split screen matches and menu
    # walks on scripted pads, with frame times. Never installed or packaged.
    rage_game(monkeywars_runner)
endif()
include(cmake/package.cmake)
