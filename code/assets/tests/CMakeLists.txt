# SPDX-License-Identifier: GPL-3.0-or-later
# Co-located unit tests of the asset subsystem: the pack decoders, the plain cartridge reader with the Pack plugin
# and the animation clips. cmake/test_discovery.cmake adds this directory and labels the tests unit.

find_package(Threads REQUIRED)

# The code root, so a test names its units as assets/....
function(assets_test target)
    add_executable(${target} ${ARGN})
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code")
    target_compile_features(${target} PRIVATE c_std_23)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES TIMEOUT 20)
endfunction()

# The directory, level, model, cache and RNC decoders of pack_loader.c over the RNC unpacker of pack_cart.c.
assets_test(assets_test_pack_loader test_pack_loader.c ../pack_loader.c ../pack_cart.c)
target_link_libraries(assets_test_pack_loader PRIVATE motech_pack Threads::Threads)

# Pack_Mount, Pack_Plugin and the cartridge reader over a generated user tree.
assets_test(assets_test_pack_cart test_pack_cart.c ../pack_cart.c ../pack_plugin.c)
target_link_libraries(assets_test_pack_cart PRIVATE motech_pack Threads::Threads)

# The animation clip decoder, alone so the test needs no game objects.
assets_test(assets_test_anim_clip test_anim_clip.c ../anim_clip.c)
target_link_libraries(assets_test_anim_clip PRIVATE m)
