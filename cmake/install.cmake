# SPDX-License-Identifier: GPL-3.0-or-later
# Installer module (packaging/native): user tree, ROM identity, extracted assets. The game's facts (names, dump table)
# come from the project manifest and are generated into the binary; the module itself holds none.
set(RAGE_PROJECT_MANIFEST "${RAGE_PORT_DIR}/manifest.json"
    CACHE FILEPATH "Project manifest with the install facts and the dump table")
set(install_generated "${CMAKE_CURRENT_BINARY_DIR}/generated/install")
file(MAKE_DIRECTORY "${install_generated}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${RAGE_PROJECT_MANIFEST}")

# Writes `output`, the C file defining inst_game (packaging/native/inst.h) from the install facts and the dump table of
# `manifest`, plus `extra_rows` (more dump rows). The module holds no game facts: a second game is a second
# manifest through this function and nothing else (tests/install builds a fake one). The game, package and
# product names come back to the caller as RAGE_GAME, RAGE_PACKAGE and RAGE_PRODUCT.
function(install_generate_facts manifest output extra_rows)
    file(READ "${manifest}" install_manifest)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${manifest}")
    foreach(key game title product package)
        string(JSON value ERROR_VARIABLE error GET "${install_manifest}" install ${key})
        if(error OR NOT value MATCHES "^[ -~]+$" OR value MATCHES "[\"\\\\]")
            message(FATAL_ERROR "Project manifest ${manifest}: install.${key} must be printable text without quotes")
        endif()
        set(install_${key} "${value}")
    endforeach()
    # Keep deployed user data under its existing directory across a package rename.
    string(JSON install_user_dir ERROR_VARIABLE user_dir_missing GET "${install_manifest}" install user_dir)
    if(user_dir_missing)
        set(install_user_dir "${install_package}")
    endif()
    if(NOT install_user_dir MATCHES "^[a-zA-Z0-9_-]+$")
        message(FATAL_ERROR "Project manifest ${manifest}: install.user_dir must be a single path component")
    endif()
    # Game pack identifier under <USER_DIR>/games/<game_id>/ (defaults to install.game when omitted).
    string(JSON install_game_id ERROR_VARIABLE game_id_missing GET "${install_manifest}" install game_id)
    if(game_id_missing)
        set(install_game_id "${install_game}")
    endif()
    if(NOT install_game_id MATCHES "^[a-z0-9_-]+$")
        message(FATAL_ERROR "Project manifest ${manifest}: install.game_id must be a single lowercase component")
    endif()
    # One C row per dump: {id, label, cart, revision, sha256, sha1, size, supported}.
    string(JSON dump_count ERROR_VARIABLE error LENGTH "${install_manifest}" dumps)
    if(error OR dump_count LESS 1)
        message(FATAL_ERROR "Project manifest ${manifest}: dumps must list the known dumps")
    endif()
    set(dump_rows "")
    set(dump_supported 0)
    math(EXPR dump_last "${dump_count}-1")
    foreach(index RANGE 0 ${dump_last})
        foreach(field id label cart revision sha256 sha1 size supported)
            string(JSON ${field} ERROR_VARIABLE error GET "${install_manifest}" dumps ${index} ${field})
            if(error)
                message(FATAL_ERROR "Project manifest ${manifest}: dumps[${index}].${field} is missing")
            endif()
        endforeach()
        string(LENGTH "${cart}" cart_length)
        string(LENGTH "${sha256}" sha256_length)
        string(LENGTH "${sha1}" sha1_length) # (CMake regular expressions have no {n} counts)
        if(NOT id MATCHES "^[a-z0-9-]+$" OR NOT label MATCHES "^[ -~]+$" OR label MATCHES "[\"\\\\]" OR
           NOT cart MATCHES "^[A-Z0-9]+$" OR NOT cart_length EQUAL 4 OR NOT revision MATCHES "^[0-9]+$" OR
           NOT sha256 MATCHES "^[0-9a-f]+$" OR NOT sha256_length EQUAL 64 OR NOT sha1 MATCHES "^[0-9a-f]+$" OR
           NOT sha1_length EQUAL 40 OR NOT size MATCHES "^[1-9][0-9]*$")
            message(FATAL_ERROR "Project manifest ${manifest}: dumps[${index}] (${id}) is malformed")
        endif()
        if(supported STREQUAL "ON")
            set(supported true)
            math(EXPR dump_supported "${dump_supported}+1")
        else()
            set(supported false)
        endif()
        string(APPEND dump_rows "    {\"${id}\", \"${label}\", \"${cart}\", ${revision}, \"${sha256}\", \"${sha1}\", ${size}u, ${supported}},\n")
    endforeach()
    if(dump_supported LESS 1)
        message(FATAL_ERROR "Project manifest ${manifest}: at least one dump must be supported (found ${dump_supported})")
    endif()
    file(CONFIGURE OUTPUT "${output}" CONTENT "/* Generated from ${manifest} (cmake/install.cmake). */
#include \"packaging/native/inst.h\"
extern const char inst_version[];
static const InstDump dumps[] = {
${dump_rows}${extra_rows}};
const InstGame inst_game = {\"${install_game}\", \"${install_game_id}\", \"${install_title}\", \"${install_product}\", \"${install_package}\",
                            \"${install_user_dir}\",
                            inst_version, dumps, sizeof dumps / sizeof dumps[0]};
" @ONLY)
    set(RAGE_GAME "${install_game}" PARENT_SCOPE)
    set(RAGE_PACKAGE "${install_package}" PARENT_SCOPE)
    set(RAGE_PRODUCT "${install_product}" PARENT_SCOPE)
endfunction()
install_generate_facts("${RAGE_PROJECT_MANIFEST}" "${install_generated}/inst_facts.c" "")

# Version text, refreshed every build: "<package> <semver> <git sha>", and VERSION for the program tree.
set(version_args "-DVERSION=${RAGE_VERSION}" "-DOVERRIDE=${RAGE_PACKAGE_VERSION}")
if(NOT ANDROID AND CMAKE_BUILD_TYPE STREQUAL "Release")
    include("${CMAKE_CURRENT_LIST_DIR}/package_version.cmake")
    rage_package_version_tool(version_tool)
    list(APPEND version_args "-DTOOL=${version_tool}")
endif()
add_custom_target(rage_version
    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}" "-DOUTPUT=${install_generated}"
        "-DPACKAGE=${RAGE_PACKAGE}" ${version_args} -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/version.cmake"
    BYPRODUCTS "${install_generated}/inst_version.c" "${install_generated}/VERSION"
    VERBATIM)
execute_process(COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}" "-DOUTPUT=${install_generated}"
    "-DPACKAGE=${RAGE_PACKAGE}" ${version_args} -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/version.cmake")
# The version text names the commit, so it is a library of its own that only the game and the setup program link
# (RAGE_BUILD_VERSION, set by rage_carries_build_version). A test program links a fixed text, and a new commit relinks no test.
add_library(rage_build_version STATIC "${install_generated}/inst_version.c")
add_dependencies(rage_build_version rage_version)
file(CONFIGURE OUTPUT "${install_generated}/inst_version_test.c" @ONLY
    CONTENT "/* Generated by cmake/install.cmake. */
const char inst_version[] = \"@RAGE_PACKAGE@ @RAGE_VERSION@ test\";
const char inst_build_version[] = \"@RAGE_VERSION@\";
")
add_library(rage_test_version STATIC "${install_generated}/inst_version_test.c")
function(rage_carries_build_version target)
    set_target_properties(${target} PROPERTIES RAGE_BUILD_VERSION ON)
endfunction()

# Shimmy, the shared installer kit: the setup wizard (shimmy_installer_main), shortcuts, install modes, the crash
# reporter and the uninstaller. MonkeyWars gives it only the install callback and brand assets
# (packaging/native/inst_shimmy.c). Its own tests stay out of this tree's CTest. The desktop builds take its native
# windows. Android shows them through Shimmy's own Activities, so its native library has no window. Shimmy also owns
# the SDL3 Wayland keyboard patch (cmake/sdl3.cmake) and the Linux Debian Recommends (cmake/package.cmake).
if(ANDROID)
    set(SHIMMY_BUILD_GUI OFF CACHE BOOL "" FORCE)
else()
    set(SHIMMY_BUILD_GUI ON CACHE BOOL "" FORCE)
endif()
# The game opens its web links through shimmy_runtime (code/sys/sys_support.c). Nothing else of it is linked.
set(SHIMMY_BUILD_RUNTIME ON CACHE BOOL "" FORCE)
set(SHIMMY_BUILD_ANDROID_TESTS OFF CACHE BOOL "" FORCE)
rage_dep(shimmy https://github.com/MoAttic/Shimmy.git dafaaa2c299e3e564a8ae0d16f7d0c61582d214c EXCLUDE_FROM_ALL)
set(BUILD_TESTING OFF)
set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
set(CMAKE_DISABLE_PRECOMPILE_HEADERS ON)
FetchContent_MakeAvailable(shimmy)
unset(CMAKE_DISABLE_PRECOMPILE_HEADERS)
unset(CMAKE_COMPILE_WARNING_AS_ERROR)
unset(BUILD_TESTING)
if(TARGET SDL3-static AND DEFINED sdl3_SOURCE_DIR)
    shimmy_patch_sdl3_wayland(TARGET SDL3-static SOURCE_DIR "${sdl3_SOURCE_DIR}")
endif()

# SHA-256 and uncompressed .pk3 reader are shared by the installer and the engine.
add_library(rage_sha256 STATIC code/qcommon/com_sha256.c)
target_include_directories(rage_sha256 PUBLIC code)
# The notes of a run (code/qcommon/com_note.h). Every library that writes one links it.
add_library(rage_note STATIC code/qcommon/com_note.c)
target_compile_features(rage_note PUBLIC c_std_23)
target_include_directories(rage_note PUBLIC code)
rw_warnings(rage_note)
rage_safety(rage_note)
add_library(rage_pk3 STATIC code/assets/pack_pk3.c)
target_compile_features(rage_pk3 PUBLIC c_std_23)
target_include_directories(rage_pk3 PUBLIC code)
target_link_libraries(rage_pk3 PUBLIC motech_core)
rw_warnings(rage_pk3)
rage_safety(rage_pk3)
include("${CMAKE_CURRENT_LIST_DIR}/host_tool.cmake")
rage_host_tool(RAGE_EMBED_BINARY embed_binary cmake/tools/embed_binary.c)
if(BUILD_TESTING OR RAGE_INSTALL_TEST)
    rage_host_tool(RAGE_FIXTURES make_fixtures tests/install/make_fixtures.c -lz)
endif()
# The installer and packaging tests write many small files and the game syncs each one, which takes seconds on a busy shared
# disk. RAGE_TEST_SCRATCH may name a folder in memory for them.
set(RAGE_TEST_SCRATCH "" CACHE PATH "Folder for the files the installer and packaging tests write, instead of the build tree")
# rage_test_scratch(<out>): the folder of this directory's tests. With RAGE_TEST_SCRATCH it is one of this build's own.
function(rage_test_scratch out)
    set(dir "${CMAKE_CURRENT_BINARY_DIR}")
    if(RAGE_TEST_SCRATCH)
        string(MD5 id "${dir}")
        set(dir "${RAGE_TEST_SCRATCH}/${id}")
        file(MAKE_DIRECTORY "${dir}")
    endif()
    set(${out} "${dir}" PARENT_SCOPE)
endfunction()
# The installer M (Pixel Sagas Turok font, OFL 1.1) on every platform. inst_shimmy.c styles it with its floating glow
# once for the Shimmy descriptor: the setup and uninstaller window icons and headers.
set(installer_m_source "${CMAKE_CURRENT_SOURCE_DIR}/packaging/icons/monkeywars-installer-m.png")
set(installer_m_c "${install_generated}/inst_m_png.c")
add_custom_command(OUTPUT "${installer_m_c}"
    COMMAND "${RAGE_EMBED_BINARY}"
        --input "${installer_m_source}" --output "${installer_m_c}" --symbol inst_m_png
    DEPENDS "${installer_m_source}" "${RAGE_EMBED_BINARY}"
    COMMENT "Embedding the installer M"
    VERBATIM)
# The button prompt files the pack export writes to textures/ui/buttons and data/ui/buttons, one generated unit each.
set(steel_dir "${CMAKE_CURRENT_SOURCE_DIR}/code/assets/ui")
set(steel_embedded "")
foreach(steel atlas_json:data/ui/buttons/atlas.json metrics_json:data/ui/buttons/cap-metrics.json
        atlas_png:textures/ui/buttons/atlas.png font:textures/ui/buttons/font.png
        cap_left:textures/ui/buttons/cap-left.png cap_middle:textures/ui/buttons/cap-middle.png
        cap_right:textures/ui/buttons/cap-right.png pill_red_left:textures/ui/buttons/pill-red-left.png
        pill_red_middle:textures/ui/buttons/pill-red-middle.png pill_red_right:textures/ui/buttons/pill-red-right.png
        pill_black_left:textures/ui/buttons/pill-black-left.png pill_black_middle:textures/ui/buttons/pill-black-middle.png
        pill_black_right:textures/ui/buttons/pill-black-right.png)
    string(REPLACE ":" ";" steel_parts "${steel}")
    list(GET steel_parts 0 steel_symbol)
    list(GET steel_parts 1 steel_file)
    set(steel_c "${install_generated}/inst_steel_${steel_symbol}.c")
    add_custom_command(OUTPUT "${steel_c}"
        COMMAND "${RAGE_EMBED_BINARY}"
            --input "${steel_dir}/${steel_file}" --output "${steel_c}" --symbol inst_steel_${steel_symbol}
        DEPENDS "${steel_dir}/${steel_file}" "${RAGE_EMBED_BINARY}"
        COMMENT "Embedding the steel cap ${steel_file}"
        VERBATIM)
    list(APPEND steel_embedded "${steel_c}")
endforeach()
# The four menu cursor pictures the pack export writes to textures/ui, one generated unit each.
set(cursor_embedded "")
foreach(cursor normal:textures/ui/cursor.png hover:textures/ui/cursor_hover.png
        tekbow_normal:textures/ui/cursor_tekbow.png tekbow_hover:textures/ui/cursor_tekbow_hover.png)
    string(REPLACE ":" ";" cursor_parts "${cursor}")
    list(GET cursor_parts 0 cursor_symbol)
    list(GET cursor_parts 1 cursor_file)
    set(cursor_c "${install_generated}/inst_cursor_${cursor_symbol}.c")
    add_custom_command(OUTPUT "${cursor_c}"
        COMMAND "${RAGE_EMBED_BINARY}"
            --input "${steel_dir}/${cursor_file}" --output "${cursor_c}" --symbol inst_cursor_${cursor_symbol}
        DEPENDS "${steel_dir}/${cursor_file}" "${RAGE_EMBED_BINARY}"
        COMMENT "Embedding the menu cursor ${cursor_file}"
        VERBATIM)
    list(APPEND cursor_embedded "${cursor_c}")
endforeach()
add_custom_target(rage_install_icon_gen DEPENDS "${installer_m_c}" ${steel_embedded} ${cursor_embedded})
# The Android installer reads its header icon from an APK asset, so the build host styles the same M with the same C
# code (packaging/android/android.cmake packs it). tests/install checks it holds the pixels the native installers draw.
if(ANDROID OR BUILD_TESTING)
    set(glow_icon_badge_c "${install_generated}/shimmy_support_badge_png.c")
    execute_process(COMMAND "${CMAKE_COMMAND}"
        "-DIN=${shimmy_SOURCE_DIR}/assets/kofi-badge.png"
        "-DOUT=${glow_icon_badge_c}"
        -DSYMBOL=shimmy_support_badge_png_bytes
        -P "${shimmy_SOURCE_DIR}/cmake/ShimmyEmbedFile.cmake"
        COMMAND_ERROR_IS_FATAL ANY)
    rage_host_tool(RAGE_GLOW_ICON glow_icon cmake/tools/glow_icon.c
        ARGS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_icon.c" "${shimmy_SOURCE_DIR}/src/shimmy_png.c"
        "${shimmy_SOURCE_DIR}/src/shimmy_inflate.c" "${glow_icon_badge_c}"
        "-I${CMAKE_CURRENT_SOURCE_DIR}" "-I${shimmy_SOURCE_DIR}/include")
    set(RAGE_GLOW_ICON_PNG "${CMAKE_BINARY_DIR}/monkeywars_glow_icon.png")
    add_custom_command(OUTPUT "${RAGE_GLOW_ICON_PNG}"
        COMMAND "${RAGE_GLOW_ICON}" --input "${installer_m_source}" --output "${RAGE_GLOW_ICON_PNG}" --size 256
        DEPENDS "${installer_m_source}" "${RAGE_GLOW_ICON}"
        COMMENT "Styling the installer M with its glow"
        VERBATIM)
    add_custom_target(rage_glow_icon DEPENDS "${RAGE_GLOW_ICON_PNG}")
endif()
set(install_sources ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_rom.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_sha1.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_cart_plan.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_i18n.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_letters.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_title.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_sprite.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_icon.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_version_compare.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_shimmy.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_upgrade.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_register.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_setup_cli.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_manifest.c ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_paths.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_portable.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_media.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_png.c ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_texture.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_world.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_cart_convert.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_cart_layouts.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_images.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_embedded.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_steel.c ${steel_embedded}
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_cursor.c ${cursor_embedded}
    ${CMAKE_CURRENT_SOURCE_DIR}/code/assets/ui/gen/skin_pixels.c
    ${CMAKE_CURRENT_SOURCE_DIR}/code/ui/mwui_theme.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_glb.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_level.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_json_text.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_cues.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_model.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_export.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_slideshow.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_midi.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_wav.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_audio.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_import.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_catalog.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_catalog_cart.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_text.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_inbox.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_packs.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_record.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_content.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_zip.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_light.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_light_code.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_light_image.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_light_scene.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_light_tiles.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_light_walls.c
    ${CMAKE_CURRENT_SOURCE_DIR}/code/qcommon/com_json.c
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/native/inst_assets.c "${installer_m_c}")
# The tracked light of the levels (code/assets/light), 7.5 MB. Only the game carries it, by the property RAGE_LIGHT_FILES. Every other
# program links an empty list, and its import makes no light pack.
set(light_digests "")
foreach(level RANGE 35)
    string(LENGTH "${level}" light_digits)
    math(EXPR light_zeros "4 - ${light_digits}")
    string(REPEAT "0" ${light_zeros} light_zeros)
    foreach(kind tiles air json)
        set(light_file "${CMAKE_CURRENT_SOURCE_DIR}/code/assets/light/${light_zeros}${level}.${kind}")
        file(SHA256 "${light_file}" light_digest)
        string(APPEND light_digests "${light_digest}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${light_file}")
    endforeach()
endforeach()
string(SHA256 light_digest "${light_digests}")
add_library(rage_light_files STATIC packaging/native/inst_light_files.c)
add_library(rage_light_none STATIC packaging/native/inst_light_none.c)
target_compile_definitions(rage_light_files PRIVATE "RAGE_LIGHT_DIGEST=\"${light_digest}\"")
foreach(light rage_light_files rage_light_none)
    target_include_directories(${light} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}")
    rw_warnings(${light})
    rage_safety(${light})
endforeach()
find_package(Threads REQUIRED)
function(install_library name facts)
    add_library(${name} STATIC ${install_sources} "${facts}")
    add_dependencies(${name} rage_install_icon_gen)
    target_include_directories(${name} PUBLIC "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}")
    # The skin renderer and the theme table include their headers bare, as the skin_gen tool builds them.
    target_include_directories(${name} PRIVATE "${PROJECT_SOURCE_DIR}/code/ui" "${PROJECT_SOURCE_DIR}/code/assets/ui/gen")
    target_link_libraries(${name} PUBLIC rage_sha256 rage_note rage_pk3 motech_pack motech_installer motech_character moa_example_mods shimmy
        Threads::Threads
        "$<IF:$<BOOL:$<TARGET_PROPERTY:RAGE_BUILD_VERSION>>,rage_build_version,rage_test_version>"
        "$<IF:$<BOOL:$<TARGET_PROPERTY:RAGE_LIGHT_FILES>>,rage_light_files,rage_light_none>")
    if(UNIX)
        target_link_libraries(${name} PUBLIC m)
    endif()
    if(WIN32) # the uninstall entry of inst_register.c
        target_link_libraries(${name} PUBLIC advapi32)
    endif()
    rw_warnings(${name})
    rage_safety(${name})
endfunction()
install_library(rage_install "${install_generated}/inst_facts.c")
# rage_install_instrumented is the installer the determinism tests read: the shipped library, or under RAGE_SANITIZERS the
# same sources with the sanitizers in them (the shipped library has none).
if(BUILD_TESTING AND RAGE_SANITIZERS)
    install_library(rage_install_instrumented "${install_generated}/inst_facts.c")
    target_link_libraries(rage_install_instrumented PUBLIC rage_options)
    target_compile_options(rage_install_instrumented PRIVATE -fno-sanitize-recover=all)
elseif(BUILD_TESTING)
    add_library(rage_install_instrumented ALIAS rage_install)
endif()
rw_warnings(rage_sha256)
rage_safety(rage_sha256)

if(RAGE_INSTALL_TEST)
    # Fixture rows: two fake "supported" dumps whose hashes are taken from the generated fixtures. Only the
    # *_test variants carry them; the shipped game links rage_install.
    set(RAGE_INSTALL_FIXTURES "${CMAKE_CURRENT_BINARY_DIR}/install-fixtures")
    function(rage_rom_fixture kind)
        execute_process(COMMAND "${RAGE_FIXTURES}" fake-rom --kind "${kind}"
            --out "${RAGE_INSTALL_FIXTURES}/${kind}.z64" COMMAND_ERROR_IS_FATAL ANY)
    endfunction()
    set(fixture_rows "")
    foreach(kind good alt)
        rage_rom_fixture("${kind}")
        file(SHA256 "${RAGE_INSTALL_FIXTURES}/${kind}.z64" fixture_sha256)
        file(SHA1 "${RAGE_INSTALL_FIXTURES}/${kind}.z64" fixture_sha1)
        file(SIZE "${RAGE_INSTALL_FIXTURES}/${kind}.z64" fixture_size)
        string(APPEND fixture_rows "    {\"fake-${kind}\", \"test fixture ${kind}\", \"NRWE\", 1, \"${fixture_sha256}\", "
            "\"${fixture_sha1}\", ${fixture_size}u, true},\n")
    endforeach()
    install_generate_facts("${RAGE_PROJECT_MANIFEST}" "${install_generated}/inst_facts_test.c" "${fixture_rows}")
    install_library(rage_install_test "${install_generated}/inst_facts_test.c")
    target_compile_definitions(rage_install_test PUBLIC RAGE_INSTALL_TEST=1)
endif()
