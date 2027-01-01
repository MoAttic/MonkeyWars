# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the asset subsystem: the PNG, texture, model and level readers over the MoTech VFS with the
# Pack plugin, and the animation clips. cmake/test_discovery.cmake adds this directory and labels the tests unit.

find_package(Threads REQUIRED)

# The code root, so a test names its units as assets/....
function(assets_test target)
    add_executable(${target} ${ARGN})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(${target} PRIVATE _GNU_SOURCE)
    target_compile_features(${target} PRIVATE c_std_23)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES TIMEOUT 20)
endfunction()

# The art in the program, which the asset library carries.
if(TARGET rw_assets)
    assets_test(assets_test_builtin_art test_builtin_art.c)
    target_link_libraries(assets_test_builtin_art PRIVATE "$<LINK_GROUP:RESCAN,rw_assets,rw_sys>" motech_pack
        Threads::Threads m)
endif()

# The PNG decoder alone.
assets_test(assets_test_pack_png test_pack_png.c ../pack_png.c ../pack_texture.c)
target_link_libraries(assets_test_pack_png PRIVATE motech_pack)

# The layered mount with the units it calls: the catalog of the additive packs and its JSON reader.
set(assets_mount ../pack_plugin.c ../pack_additive.c ../pack_weapon.c ../../qcommon/com_json.c)

# Image and world texture loading, and a mod layer that overrides a .pk3 pack through Pack_MountGame.
assets_test(assets_test_pack_texture test_pack_texture.c ../pack_texture.c ../pack_png.c ${assets_mount})
target_include_directories(assets_test_pack_texture PRIVATE "${PROJECT_SOURCE_DIR}")
target_link_libraries(assets_test_pack_texture PRIVATE rage_pk3 rage_install motech_pack motech_character Threads::Threads)

# Comprehensive unit test for STORE .pk3 mmap/pread, 4-tier VFS override priority, additive editions,
# live zero-restart Pack_Reload, roms/ inbox consumption & rejection, and unified <USER_DIR> paths.
assets_test(assets_test_pk3_vfs_inbox test_pk3_vfs_inbox.c ${assets_mount})
target_include_directories(assets_test_pk3_vfs_inbox PRIVATE "${PROJECT_SOURCE_DIR}")
target_link_libraries(assets_test_pk3_vfs_inbox PRIVATE rage_pk3 rage_install motech_pack motech_character Threads::Threads)
# The test makes up the ROM of an example mod, which the library knows by its digest.
target_link_options(assets_test_pk3_vfs_inbox PRIVATE "LINKER:--wrap=moa_mods_identify")

# The catalog of the additive packs, on packs written by the test.
assets_test(assets_test_pack_additive test_pack_additive.c ../pack_additive.c ../pack_weapon.c ../pack_arsenal.c ../pack_cast.c
    ../pack_unlock.c ../../qcommon/com_json.c)
target_include_directories(assets_test_pack_additive PRIVATE "${PROJECT_SOURCE_DIR}")
target_link_libraries(assets_test_pack_additive PRIVATE rage_pk3 rage_install motech_pack motech_character)

# The document of a pack weapon and the pose of its clips, over a file system in memory.
assets_test(assets_test_pack_weapon test_pack_weapon.c ../pack_weapon.c ../pack_weapon_view.c ../../qcommon/com_json.c)
target_include_directories(assets_test_pack_weapon PRIVATE "${PROJECT_SOURCE_DIR}")
target_link_libraries(assets_test_pack_weapon PRIVATE motech_pack m)

# The scripts of MoAExampleMods in the MoA plugin of MoTech, built from their sources against the table of this game. The
# weapon script runs beside the hands that the game has in C.
if(RAGE_MOA)
    set(moa_modules "${CMAKE_CURRENT_BINARY_DIR}/moa_modules")
    foreach(package weapons levels)
        file(GLOB scripts CONFIGURE_DEPENDS "${moaexamplemods_SOURCE_DIR}/scripts/${package}/*.moa")
        # The table that authors build against has to be the one of this host.
        file(READ "${moaexamplemods_SOURCE_DIR}/scripts/${package}/moa.capabilities.json" theirs)
        file(READ "${RAGE_MOA_TABLE}" ours)
        string(JSON same EQUAL "${ours}" "${theirs}")
        if(NOT same)
            message(FATAL_ERROR "scripts/${package}/moa.capabilities.json of MoAExampleMods is not ${RAGE_MOA_TABLE}")
        endif()
        set(sources "${CMAKE_CURRENT_BINARY_DIR}/moa_packages/${package}")
        file(REMOVE_RECURSE "${sources}")
        foreach(file IN LISTS scripts ITEMS "${moaexamplemods_SOURCE_DIR}/scripts/${package}/moa.json" "${RAGE_MOA_TABLE}")
            get_filename_component(name "${file}" NAME)
            configure_file("${file}" "${sources}/${name}" COPYONLY)
        endforeach()
        set(built "${moa_modules}/${package}.built")
        add_custom_command(OUTPUT "${built}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${moa_modules}/${package}"
            COMMAND moa build "${sources}" --out "${moa_modules}/${package}"
            COMMAND "${CMAKE_COMMAND}" -E touch "${built}"
            DEPENDS moa ${scripts} "${moaexamplemods_SOURCE_DIR}/scripts/${package}/moa.json" "${RAGE_MOA_TABLE}"
            COMMENT "Building the MoA scripts for ${package}"
            VERBATIM)
        add_custom_target(assets_moa_${package} DEPENDS "${built}")
    endforeach()
    foreach(unit weapon level)
        set(test assets_test_pack_moa_${unit})
        assets_test(${test} test_pack_moa_${unit}.c ../pack_weapon.c ../../qcommon/com_json.c)
        rage_moa_host(${test})
        target_link_libraries(${test} PRIVATE motech_pack m)
        add_dependencies(${test} assets_moa_weapons assets_moa_levels)
        set_tests_properties(${test} PROPERTIES ENVIRONMENT "MOA_MODULES=${moa_modules}")
    endforeach()
    target_sources(assets_test_pack_moa_weapon PRIVATE ../../fighter/arms_trigger.c)
endif()

# The content header of a mounted user folder. The test stands in for the identity that the build writes.
assets_test(assets_test_pack_manifest test_pack_manifest.c ../pack_manifest.c ../../qcommon/com_content.c ${assets_mount})
target_include_directories(assets_test_pack_manifest PRIVATE "${PROJECT_SOURCE_DIR}")
target_link_libraries(assets_test_pack_manifest PRIVATE rage_pk3 rage_sha256 rage_install motech_pack motech_character Threads::Threads m)

# The arena and scene readers of a pack.
foreach(unit arena scene)
    assets_test(assets_test_pack_${unit} test_pack_${unit}.c ../pack_arena.c ../pack_scene.c ../pack_model.c
        ../../qcommon/com_json.c)
    target_link_libraries(assets_test_pack_${unit} PRIVATE motech_pack m)
endforeach()

# The numbers of pack characters, over packs that the test fakes.
assets_test(assets_test_pack_cast test_pack_cast.c ../pack_cast.c ../pack_unlock.c)
target_include_directories(assets_test_pack_cast PRIVATE "${PROJECT_SOURCE_DIR}")
target_link_libraries(assets_test_pack_cast PRIVATE motech_pack)

# The Unlock All switches of the packs over the real cvars and the real unlock question, over packs that the test fakes.
assets_test(assets_test_pack_cheats test_pack_cheats.c ../pack_cheats.c ../pack_unlock.c ../pack_cast.c)
target_include_directories(assets_test_pack_cheats PRIVATE "${PROJECT_SOURCE_DIR}")
target_link_libraries(assets_test_pack_cheats PRIVATE motech_core motech_pack)

# The switches of the installed packs and mods over real packs, the real cvars and their file.
assets_test(assets_test_pack_shelf test_pack_shelf.c ../pack_shelf.c ../pack_shelf_switch.c ../pack_additive.c ../pack_weapon.c
    ../../qcommon/com_json.c)
target_include_directories(assets_test_pack_shelf PRIVATE "${PROJECT_SOURCE_DIR}")
target_link_libraries(assets_test_pack_shelf PRIVATE rage_pk3 rage_install motech_pack motech_character motech_core)

# The registry of the pickups, over a pack that the test fakes.
assets_test(assets_test_pack_pickup test_pack_pickup.c ../pack_pickup.c ../pack_pickup_base.c ../../qcommon/com_json.c)
target_include_directories(assets_test_pack_pickup PRIVATE "${PROJECT_SOURCE_DIR}")
target_link_libraries(assets_test_pack_pickup PRIVATE motech_pack m)

# The reader of one pack character: its model, rig, clips and ragdoll, and its gib sheet.
foreach(unit fighter gibs)
    assets_test(assets_test_pack_${unit} test_pack_${unit}.c ../pack_fighter.c ../pack_doll.c ../pack_gibs.c ../pack_model.c
        ../../qcommon/com_json.c)
    target_link_libraries(assets_test_pack_${unit} PRIVATE motech_pack motech_character motech_animation motech_physics m)
endforeach()

# The plan of a pack arena, seen from above.
assets_test(assets_test_pack_plan test_pack_plan.c ../pack_plan.c)
target_link_libraries(assets_test_pack_plan PRIVATE motech_pack m)

# The GLB model reader over com_json.
assets_test(assets_test_pack_model test_pack_model.c ../pack_model.c ../../qcommon/com_json.c)
target_link_libraries(assets_test_pack_model PRIVATE motech_pack m)

# Level geometry and sections, with a mod section override.
assets_test(assets_test_pack_level test_pack_level.c ../pack_level.c ../pack_model.c ../../qcommon/com_json.c)
target_link_libraries(assets_test_pack_level PRIVATE motech_pack m)

# The lighting overlays: every built in arena pair, a pack's pair and each refusal.
assets_test(assets_test_pack_overlay test_pack_overlay.c ../pack_overlay.c ../../qcommon/com_json.c)
target_include_directories(assets_test_pack_overlay PRIVATE "${CMAKE_BINARY_DIR}/generated")
target_link_libraries(assets_test_pack_overlay PRIVATE motech_pack m)

# The baked light of a level, over bakes that the test writes. The test answers for the catalog of the arenas.
assets_test(assets_test_pack_light test_pack_light.c ../pack_light.c ../pack_texture.c ../pack_png.c
    ../../qcommon/com_json.c)
target_link_libraries(assets_test_pack_light PRIVATE rage_sha256 motech_pack motech_render m)

# The light profile of a level, whose lights the game takes in its own units.
assets_test(assets_test_pack_light_profile test_pack_light_profile.c ../pack_light_profile.c ../../qcommon/com_json.c)
target_link_libraries(assets_test_pack_light_profile PRIVATE rage_sha256 motech_pack motech_render m)

# The cloud layers of a pack arena: the values and every refusal of sky.json.
assets_test(assets_test_pack_sky test_pack_sky.c ../pack_sky.c ../../qcommon/com_json.c)
target_link_libraries(assets_test_pack_sky PRIVATE motech_pack m)

# Malformed and odd sized inputs of the same readers over a faked VFS: only the MoTech headers, none of its code.
assets_test(assets_test_pack_bounds test_pack_bounds.c ../pack_png.c ../pack_texture.c ../pack_model.c ../pack_level.c
    ../../qcommon/com_json.c)
target_include_directories(assets_test_pack_bounds PRIVATE
    "$<TARGET_PROPERTY:motech_pack,INTERFACE_INCLUDE_DIRECTORIES>"
    "$<TARGET_PROPERTY:motech_core,INTERFACE_INCLUDE_DIRECTORIES>")
target_link_libraries(assets_test_pack_bounds PRIVATE m)

# Malformed .pk3 archives and concurrent reads without a mapping.
assets_test(assets_test_pk3_bounds test_pk3_bounds.c)
target_link_libraries(assets_test_pk3_bounds PRIVATE rage_pk3 Threads::Threads)

# Hostile counts and offsets for the clip decoder and the pack repairs.
assets_test(assets_test_repair_bounds test_repair_bounds.c ../anim_clip.c ../particle_sounds.c)

# The animation clip decoder, alone so the test needs no game objects.
assets_test(assets_test_anim_clip test_anim_clip.c ../anim_clip.c)
target_link_libraries(assets_test_anim_clip PRIVATE m)

# The impact sound repair of the particle effects pack, on built packs.
assets_test(assets_test_particle_sounds test_particle_sounds.c ../particle_sounds.c)

# The same repair on the real particle effects pack of every cartridge edition, converted as the importer converts it: a
# slice test, skipped (77) without ROMs.
set(RAGE_INSTALL_ROM_DIR "" CACHE PATH "Directory holding baserom.<id>.z64 files for real-ROM installer tests")
set(native "${PROJECT_SOURCE_DIR}/packaging/native")
add_executable(assets_test_particle_sounds_rom test_particle_sounds_rom.c ../particle_sounds.c
    "${native}/inst_cart_convert.c" "${native}/inst_cart_layouts.c" "${native}/inst_sprite.c")
target_include_directories(assets_test_particle_sounds_rom PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}")
target_compile_features(assets_test_particle_sounds_rom PRIVATE c_std_23)
target_compile_options(assets_test_particle_sounds_rom PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
add_test(NAME assets_test_particle_sounds_rom COMMAND assets_test_particle_sounds_rom "${RAGE_INSTALL_ROM_DIR}")
set_tests_properties(assets_test_particle_sounds_rom PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)

# The body and the weapon slots of every fighter of the roster in the actor definitions of every cartridge edition: a slice test, skipped (77)
# without ROMs.
add_executable(assets_test_fighter_bodies_rom test_fighter_bodies_rom.c
    "${native}/inst_cart_convert.c" "${native}/inst_cart_layouts.c" "${native}/inst_sprite.c")
target_include_directories(assets_test_fighter_bodies_rom PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}")
target_compile_features(assets_test_fighter_bodies_rom PRIVATE c_std_23)
target_compile_options(assets_test_fighter_bodies_rom PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
add_test(NAME assets_test_fighter_bodies_rom COMMAND assets_test_fighter_bodies_rom "${RAGE_INSTALL_ROM_DIR}")
set_tests_properties(assets_test_fighter_bodies_rom PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)

# The moving and the still platforms of every arena of every cartridge edition: a slice test, skipped (77) without ROMs.
add_executable(assets_test_floating_platforms_rom test_floating_platforms_rom.c
    "${native}/inst_cart_convert.c" "${native}/inst_cart_layouts.c" "${native}/inst_sprite.c")
target_include_directories(assets_test_floating_platforms_rom PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}")
target_compile_features(assets_test_floating_platforms_rom PRIVATE c_std_23)
target_compile_options(assets_test_floating_platforms_rom PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
target_link_libraries(assets_test_floating_platforms_rom PRIVATE m)
add_test(NAME assets_test_floating_platforms_rom COMMAND assets_test_floating_platforms_rom "${RAGE_INSTALL_ROM_DIR}")
set_tests_properties(assets_test_floating_platforms_rom PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
