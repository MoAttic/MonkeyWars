# SPDX-License-Identifier: GPL-3.0-or-later
# The pack weapons in play (code/game/src/ARMS) and on Equipment Select, over a faked world, renderer and sound, with the real readers
# of the weapon.
cmake_minimum_required(VERSION 3.28)
get_filename_component(root "../.." ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(arms "${root}/code/game/src/ARMS")
set(units "${arms}/ARMS_LOAD.c" "${arms}/ARMS_HANDS.c" "${arms}/ARMS_SHOTS.c" "${arms}/ARMS_DRAW.c"
    "${root}/code/game/src/FRONTEND/EQUIP/EQUIP.c")
add_executable(test_pack_arms test_pack_arms.c ${units} "${root}/code/fighter/arms_trigger.c" "${root}/code/assets/pack_arsenal.c"
    "${root}/code/assets/pack_weapon.c" "${root}/code/assets/pack_weapon_view.c" "${root}/code/qcommon/com_json.c")
target_include_directories(test_pack_arms PRIVATE "${root}/code/game/include" "${root}/code/game/src" "${root}/code"
    "${root}/code/assets/tests" "${root}")
target_compile_definitions(test_pack_arms PRIVATE NON_MATCHING VERSION_US _LANGUAGE_C)
target_compile_options(test_pack_arms PRIVATE -fno-strict-aliasing -UNDEBUG)
if(RAGE_SANITIZERS)
    target_compile_options(test_pack_arms PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_pack_arms PRIVATE -fsanitize=address,undefined)
endif()
target_link_libraries(test_pack_arms PRIVATE motech_core motech_pack rw_modes m)
add_test(NAME pack_arms COMMAND test_pack_arms)
set_tests_properties(pack_arms PROPERTIES LABELS unit TIMEOUT 60)
