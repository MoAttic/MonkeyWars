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

# The PNG decoder alone.
assets_test(assets_test_pack_png test_pack_png.c ../pack_png.c ../pack_texture.c)
target_link_libraries(assets_test_pack_png PRIVATE motech_pack)

# Image and world texture loading, and a mod layer that overrides a .pk3 pack through Pack_Mount.
assets_test(assets_test_pack_texture test_pack_texture.c ../pack_texture.c ../pack_png.c ../pack_plugin.c)
target_include_directories(assets_test_pack_texture PRIVATE "${PROJECT_SOURCE_DIR}")
target_link_libraries(assets_test_pack_texture PRIVATE rage_pk3 rage_install motech_pack Threads::Threads)

# Comprehensive unit test for STORE .pk3 mmap/pread, 4-tier VFS override priority, additive editions,
# live zero-restart Pack_Reload, roms/ inbox consumption & rejection, and unified <USER_DIR> paths.
assets_test(assets_test_pk3_vfs_inbox test_pk3_vfs_inbox.c ../pack_plugin.c)
target_include_directories(assets_test_pk3_vfs_inbox PRIVATE "${PROJECT_SOURCE_DIR}")
target_link_libraries(assets_test_pk3_vfs_inbox PRIVATE rage_pk3 rage_install motech_pack Threads::Threads)

# The GLB model reader over com_json.
assets_test(assets_test_pack_model test_pack_model.c ../pack_model.c ../../qcommon/com_json.c)
target_link_libraries(assets_test_pack_model PRIVATE motech_pack m)

# Level geometry and sections, with a mod section override.
assets_test(assets_test_pack_level test_pack_level.c ../pack_level.c ../pack_model.c ../../qcommon/com_json.c)
target_link_libraries(assets_test_pack_level PRIVATE motech_pack m)

# The animation clip decoder, alone so the test needs no game objects.
assets_test(assets_test_anim_clip test_anim_clip.c ../anim_clip.c)
target_link_libraries(assets_test_anim_clip PRIVATE m)
