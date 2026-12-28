# SPDX-License-Identifier: GPL-3.0-or-later
# Round trips and hostile inputs of code/assets through the real layered VFS: .pk3 packs, overrides and mods, then the
# PNG, model, level, animation and repair readers. Every tree is built under the working directory.
find_package(Threads REQUIRED)

set(assets "${PROJECT_SOURCE_DIR}/code/assets")
set(qcommon "${PROJECT_SOURCE_DIR}/code/qcommon")

function(roundtrip_test name)
    set(target rw_test_assets_roundtrip_${name})
    add_executable(${target} test_${name}.c ${ARGN})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code")
    target_compile_definitions(${target} PRIVATE _GNU_SOURCE)
    rw_warnings(${target})
    add_test(NAME assets_roundtrip_${name} COMMAND ${target})
    set_tests_properties(assets_roundtrip_${name} PROPERTIES TIMEOUT 60 LABELS slice)
endfunction()

roundtrip_test(mounts "${assets}/pack_plugin.c" "${assets}/pack_additive.c" "${assets}/pack_weapon.c" "${qcommon}/pack_mods.c" "${qcommon}/com_json.c")
target_link_libraries(rw_test_assets_roundtrip_mounts PRIVATE rage_pk3 motech_pack ${RAGE_SDL_TARGET} Threads::Threads)

roundtrip_test(decoders "${assets}/pack_png.c" "${assets}/pack_texture.c" "${assets}/pack_model.c"
    "${assets}/pack_level.c" "${qcommon}/com_json.c")
target_link_libraries(rw_test_assets_roundtrip_decoders PRIVATE motech_pack m)

roundtrip_test(repairs "${assets}/anim_clip.c" "${assets}/model_events.c" "${assets}/particle_sounds.c")
target_link_libraries(rw_test_assets_roundtrip_repairs PRIVATE m)
