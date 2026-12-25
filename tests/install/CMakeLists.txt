# SPDX-License-Identifier: GPL-3.0-or-later
# Installer tests (ctest -L install). Fixtures are generated here, never committed: no ROM data anywhere.
if(NOT RAGE_INSTALL_TEST)
    return()
endif()
foreach(kind v64 n64 pal other-game truncated zip zipstored zipmulti zipempty zipnested zipcrc badzip oversize noise game2)
    rage_rom_fixture("${kind}")
endforeach()
add_executable(test_install test_install.c)
target_link_libraries(test_install PRIVATE rage_install_test)
rw_warnings(test_install)
add_test(NAME install_module COMMAND test_install "${RAGE_INSTALL_FIXTURES}"
    "${CMAKE_CURRENT_BINARY_DIR}/module")
# The world textures and sprites as PNG files, on a real USA v1.1 ROM (RAGE_DECOMP_ROM or RAGE_TEST_ROM), else skipped.
add_executable(test_world_pack test_world_pack.c)
target_link_libraries(test_world_pack PRIVATE rage_install_test)
rw_warnings(test_world_pack)
add_test(NAME install_world_pack COMMAND test_world_pack "${RAGE_DECOMP_ROM}" "${CMAKE_CURRENT_BINARY_DIR}/world_pack")
set_tests_properties(install_world_pack PROPERTIES LABELS install TIMEOUT 600 SKIP_RETURN_CODE 77)
# The same installer built from a second, fake game's manifest alone (the module holds no game facts).
file(SHA256 "${RAGE_INSTALL_FIXTURES}/game2.z64" game2_sha256)
file(SHA1 "${RAGE_INSTALL_FIXTURES}/game2.z64" GAME2_SHA1)
set(GAME2_SHA256 "${game2_sha256}")
configure_file(game2/manifest.json.in "${CMAKE_CURRENT_BINARY_DIR}/game2-manifest.json" @ONLY)
install_generate_facts("${CMAKE_CURRENT_BINARY_DIR}/game2-manifest.json"
    "${install_generated}/inst_facts_game2.c" "")
install_library(rage_install_game2 "${install_generated}/inst_facts_game2.c")
add_executable(test_game2 test_game2.c)
target_link_libraries(test_game2 PRIVATE rage_install_game2)
rw_warnings(test_game2)
add_test(NAME install_game2 COMMAND test_game2 "${RAGE_INSTALL_FIXTURES}" "${CMAKE_CURRENT_BINARY_DIR}/game2")
add_test(NAME install_game2_clean COMMAND "${CMAKE_COMMAND}" -E rm -rf "${CMAKE_CURRENT_BINARY_DIR}/game2")
set_tests_properties(install_game2_clean PROPERTIES LABELS install FIXTURES_SETUP install_game2_work)
set_tests_properties(install_game2 PROPERTIES LABELS install TIMEOUT 60 FIXTURES_REQUIRED install_game2_work)
# Portable mode and the first launch extraction trigger over a generated program folder.
add_executable(test_portable test_portable.c)
target_link_libraries(test_portable PRIVATE rage_install)
rw_warnings(test_portable)
add_test(NAME install_portable COMMAND test_portable "${CMAKE_CURRENT_BINARY_DIR}/portable")
# The test empties its own work folder, so it needs no other test before it and passes on every repeat.
set_tests_properties(install_portable PROPERTIES LABELS "install;unit" TIMEOUT 60)
# Pack_Mount over a generated user tree: base and a mod mount into the MoTech VFS, a mod PNG override wins, the
# validator names a damaged file, the mod list and the ROM zip reader refuse what they must.
add_executable(test_pack_mount test_pack_mount.c
    "${CMAKE_SOURCE_DIR}/code/assets/pack_plugin.c"
    "${CMAKE_SOURCE_DIR}/code/assets/pack_additive.c"
    "${CMAKE_SOURCE_DIR}/code/qcommon/pack_mods.c"
    "${CMAKE_SOURCE_DIR}/code/qcommon/com_json.c"
    "${CMAKE_SOURCE_DIR}/packaging/native/inst_zip.c")
target_include_directories(test_pack_mount PRIVATE "${CMAKE_SOURCE_DIR}/code" "${CMAKE_SOURCE_DIR}")
target_link_libraries(test_pack_mount PRIVATE rage_pk3 motech_pack ${RAGE_SDL_TARGET})
rw_warnings(test_pack_mount)
add_test(NAME install_pack_mount COMMAND test_pack_mount "${CMAKE_CURRENT_BINARY_DIR}/pack_mount")
set_tests_properties(install_pack_mount PROPERTIES LABELS "install;unit" TIMEOUT 60)
# The menu text as language files: multi cart extraction, English by default, fallback and mod languages.
add_executable(test_i18n test_i18n.c)
target_link_libraries(test_i18n PRIVATE rage_install)
rw_warnings(test_i18n)
add_test(NAME install_i18n COMMAND test_i18n "${CMAKE_CURRENT_BINARY_DIR}/i18n")
set_tests_properties(install_i18n PROPERTIES LABELS "install;unit" TIMEOUT 60)
# The installer M's floating glow, the descriptor's brand icons and the Android asset the host tool styles.
add_executable(test_glow_icon test_glow_icon.c)
target_link_libraries(test_glow_icon PRIVATE rage_install)
add_dependencies(test_glow_icon rage_glow_icon)
rw_warnings(test_glow_icon)
add_test(NAME install_glow_icon COMMAND test_glow_icon "${RAGE_GLOW_ICON_PNG}")
set_tests_properties(install_glow_icon PROPERTIES LABELS "install;unit" TIMEOUT 60)
# The test empties its own work folder, so it needs no other test before it and passes on every repeat.
set_tests_properties(install_module PROPERTIES LABELS install TIMEOUT 180)
# The game's first-run flow end to end, on the game's test variant (cmake/decomp.cmake).
if(TARGET monkeywars_install_test)
    add_test(NAME install_game COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/test_game_install.sh"
        "$<TARGET_FILE:monkeywars_install_test>" "${RAGE_INSTALL_FIXTURES}" "${CMAKE_CURRENT_BINARY_DIR}/game")
    set_tests_properties(install_game PROPERTIES LABELS install TIMEOUT 300)
endif()
if(UNIX AND NOT ANDROID)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        add_executable(test_x11_backend test_x11_backend.c)
        target_link_libraries(test_x11_backend PRIVATE rage_install)
        rw_warnings(test_x11_backend)
        add_test(NAME install_x11_backend COMMAND test_x11_backend)
        set_tests_properties(install_x11_backend PROPERTIES LABELS "install;unit" TIMEOUT 30)
    endif()
    set(RAGE_INSTALL_ROM_DIR "" CACHE PATH "Directory holding baserom.<id>.z64 files for real-ROM installer tests")
    # The audio and transition files of the real ROMs' packs: samples as WAV, songs as MIDI and JSON, the whoosh sprite as PNG
    # frames, and no N64 string in a manifest, a JSON file or a MIDI file.
    add_executable(test_media_pack test_media_pack.c)
    target_link_libraries(test_media_pack PRIVATE rage_install_test)
    rw_warnings(test_media_pack)
    add_test(NAME install_media_pack COMMAND test_media_pack "${RAGE_INSTALL_ROM_DIR}"
        "${CMAKE_CURRENT_BINARY_DIR}/media_pack")
    set_tests_properties(install_media_pack PROPERTIES LABELS install TIMEOUT 900 SKIP_RETURN_CODE 77)
    # The importer on the real ROMs: audio, music and image files beside rom.z64, validated by MoTech.
    add_executable(test_import test_import.c "${CMAKE_SOURCE_DIR}/code/assets/pack_plugin.c"
        "${CMAKE_SOURCE_DIR}/code/assets/pack_additive.c" "${CMAKE_SOURCE_DIR}/code/qcommon/com_json.c")
    target_include_directories(test_import PRIVATE "${CMAKE_SOURCE_DIR}/code" "${CMAKE_SOURCE_DIR}")
    target_link_libraries(test_import PRIVATE rage_install_test motech_pack)
    rw_warnings(test_import)
    add_test(NAME install_import COMMAND test_import "${RAGE_INSTALL_ROM_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/import")
    set_tests_properties(install_import PROPERTIES LABELS install TIMEOUT 900 SKIP_RETURN_CODE 77)
    # The asset catalog: every cartridge table entry has a row and a file, on synthetic carts and on the real ROMs.
    add_executable(test_catalog test_catalog.c)
    target_link_libraries(test_catalog PRIVATE rage_install_test motech_pack)
    rw_warnings(test_catalog)
    add_test(NAME install_catalog_unit COMMAND test_catalog --unit)
    set_tests_properties(install_catalog_unit PROPERTIES LABELS "install;unit" TIMEOUT 10)
    add_test(NAME install_catalog_real COMMAND test_catalog --real "${RAGE_INSTALL_ROM_DIR}"
        "${CMAKE_CURRENT_BINARY_DIR}/catalog_real")
    set_tests_properties(install_catalog_real PROPERTIES LABELS install TIMEOUT 900 SKIP_RETURN_CODE 77)
    # Exhaustive ROM combination, permutation, sequential overwrite, and byte-order install tests.
    add_executable(test_rom_permutations test_rom_permutations.c)
    target_link_libraries(test_rom_permutations PRIVATE rage_install_test motech_pack)
    rw_warnings(test_rom_permutations)
    add_test(NAME install_rom_permutations_unit COMMAND test_rom_permutations --unit
        "${CMAKE_CURRENT_BINARY_DIR}/rom_perm_unit")
    set_tests_properties(install_rom_permutations_unit PROPERTIES LABELS "install;unit" TIMEOUT 60)
    add_test(NAME install_rom_permutations_real COMMAND test_rom_permutations --real "${RAGE_INSTALL_ROM_DIR}"
        "${CMAKE_CURRENT_BINARY_DIR}/rom_perm_real")
    set_tests_properties(install_rom_permutations_real PROPERTIES LABELS install TIMEOUT 900 SKIP_RETURN_CODE 77)
    add_executable(test_layout test_layout.c)
    target_link_libraries(test_layout PRIVATE rage_install)
    rw_warnings(test_layout)
    add_test(NAME install_layout COMMAND test_layout "${RAGE_INSTALL_ROM_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/layout")
    set_tests_properties(install_layout PROPERTIES LABELS install TIMEOUT 180 SKIP_RETURN_CODE 77)
    if(TARGET monkeywars_install_test)
        add_test(NAME install_packs_no_first_run COMMAND sh
            "${CMAKE_CURRENT_SOURCE_DIR}/test_packs_no_first_run.sh"
            "$<TARGET_FILE:monkeywars_install_test>" "${RAGE_INSTALL_ROM_DIR}"
            "${CMAKE_CURRENT_BINARY_DIR}/packs_no_first_run")
        set_tests_properties(install_packs_no_first_run PROPERTIES LABELS install TIMEOUT 180 SKIP_RETURN_CODE 77)
    endif()
endif()
# The POSIX level each test is written against, set here since a source may not define a reserved name.
foreach(target test_install test_world_pack test_game2 test_portable test_pack_mount test_i18n test_media_pack test_import
        test_catalog test_rom_permutations test_layout)
    if(TARGET ${target})
        target_compile_definitions(${target} PRIVATE _XOPEN_SOURCE=700)
    endif()
endforeach()
if(TARGET test_x11_backend)
    target_compile_definitions(test_x11_backend PRIVATE _POSIX_C_SOURCE=200809L)
endif()
