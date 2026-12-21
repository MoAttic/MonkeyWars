# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the asset subsystem: handles, the pack loader, scene assets and the animation clips.
# cmake/test_discovery.cmake adds this directory after the shim and labels the tests unit. They run against the compat
# library, so a build without it skips them.
if(NOT TARGET n64compat)
    return()
endif()

# The code and shim include roots, so a test names its units as assets/... and the shim's units as core/....
function(assets_test_paths target)
    target_include_directories(${target} PRIVATE "${N64C_SHIM_DIR}" "${PROJECT_SOURCE_DIR}/code")
endfunction()

foreach(t asset_handle pack_loader scene_assets particle_sounds)
    add_executable(assets_test_${t} test_${t}.c)
    target_link_libraries(assets_test_${t} PRIVATE n64compat)
    assets_test_paths(assets_test_${t})
    target_compile_options(assets_test_${t} PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME assets_test_${t} COMMAND assets_test_${t})
endforeach()
# The same repair on the real particle effects pack of every cartridge edition: a slice test, skipped (77) without ROMs.
add_executable(assets_test_particle_sounds_rom test_particle_sounds_rom.c)
target_link_libraries(assets_test_particle_sounds_rom PRIVATE n64compat)
assets_test_paths(assets_test_particle_sounds_rom)
target_compile_options(assets_test_particle_sounds_rom PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
add_test(NAME assets_test_particle_sounds_rom COMMAND assets_test_particle_sounds_rom "${RAGE_INSTALL_ROM_DIR}")
set_tests_properties(assets_test_particle_sounds_rom PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
# The pack loader test maps the guest image at a fixed address on a 64 bit Linux build.
if(NOT N64C_M32 AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_link_options(assets_test_pack_loader PRIVATE -no-pie ${RAGE_IMAGE_BASE_LINK_FLAG})
endif()

# The native animation clip decoder (anim_clip.c), alone so the test needs no game objects.
add_executable(assets_test_anim_clip test_anim_clip.c ../anim_clip.c)
assets_test_paths(assets_test_anim_clip)
target_compile_features(assets_test_anim_clip PRIVATE c_std_11)
target_compile_options(assets_test_anim_clip PRIVATE -Wall -Wextra -Werror)
target_link_libraries(assets_test_anim_clip PRIVATE m)
if(N64C_M32 AND NOT ANDROID)
    target_compile_options(assets_test_anim_clip PRIVATE -m32)
    target_link_options(assets_test_anim_clip PRIVATE -m32)
endif()
add_test(NAME assets_test_anim_clip COMMAND assets_test_anim_clip)
# The guest side (anim_clip_guest.c) on the checked RDRAM arena, through the shim library.
add_executable(assets_test_anim_clip_guest test_anim_clip_guest.c)
target_link_libraries(assets_test_anim_clip_guest PRIVATE n64compat)
assets_test_paths(assets_test_anim_clip_guest)
target_compile_options(assets_test_anim_clip_guest PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
add_test(NAME assets_test_anim_clip_guest COMMAND assets_test_anim_clip_guest)
set_tests_properties(assets_test_anim_clip_guest PROPERTIES TIMEOUT 20)
# The clip cache follows the bytes of a block, not only its address and size.
add_executable(assets_test_anim_clip_guest_stale test_anim_clip_guest_stale.c ../anim_clip_guest.c ../anim_clip.c)
target_link_libraries(assets_test_anim_clip_guest_stale PRIVATE m)
assets_test_paths(assets_test_anim_clip_guest_stale)
target_compile_options(assets_test_anim_clip_guest_stale PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
add_test(NAME assets_test_anim_clip_guest_stale COMMAND assets_test_anim_clip_guest_stale)
set_tests_properties(assets_test_anim_clip_guest_stale PROPERTIES TIMEOUT 20)
