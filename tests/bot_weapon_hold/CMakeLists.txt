# SPDX-License-Identifier: GPL-3.0-or-later
# How long a bot stays with its weapon, with g_botRapidSwap at 0 and at 1, for the weapons of the cartridge and of a pack.
set(nav "${PROJECT_SOURCE_DIR}/code/game/src/AI/NAV")
set(units "${nav}/WEAPONSELECT/WEAPONSELECT.c" "${nav}/RANDOMWEAPON/RANDOMWEAPON.c")
set_source_files_properties(${units} PROPERTIES INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
set(target test_bot_weapon_hold)
add_executable(${target} ${target}.c ${units})
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# Only the functions under test are linked: the rest of each game unit is dropped with its sections.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(${target} PRIVATE -Wl,-dead_strip)
else()
    target_link_options(${target} PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(${target} PRIVATE motech_pack)
add_test(NAME bot_weapon_hold COMMAND ${target})
set_tests_properties(bot_weapon_hold PROPERTIES LABELS unit TIMEOUT 10)
