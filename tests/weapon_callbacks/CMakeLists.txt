# SPDX-License-Identifier: GPL-3.0-or-later
# The damage packets, the voice handles and the contact effects of the weapon callbacks. Each test runs a few real units of the game and
# stands in for the calls they make, so neither links the game library.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(damage_packet_units "${game}/AI/BARREL/BARREL_SPAWNACTOREFFECT.c" "${game}/AI/PLAYER/PLAYERAI_INITIALIZEPLAYERHEALTH.c"
    "${game}/AI/PLAYER/PLAYERAI_UPDATEDELAYEDDAMAGE.c" "${game}/AI/PLAYER/PLAYER_ADDSLOWMOTION.c"
    "${game}/AI/PLAYER/PLAYER_DRAWTINTEDPLAYER_DATA.c" "${game}/AI/PLAYERAI/PLAYER_DRAWTINTEDPLAYER.c")
set(voice_handles_units "${game}/AI/BARREL/BARREL_SPAWNFLAGGEDEFFECTS.c"
    "${game}/AI/PLAYER/WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA.c" "${game}/DATA/NATIVE/audio.c"
    "${game}/ENGINE/PARTICLE/PARTICLE_SPAWNINTERPOLATEDTRAIL.c" "${game}/ENGINE/PARTICLE/PARTICLE_UPDATETYPEDMOTION.c")
set(contact_effect_units "${game}/ENGINE/UNICOL/INSTCOL/INSTCOL_PROCESSENTITYCONTACTS.c"
    "${PROJECT_SOURCE_DIR}/tests/plain_match/no_boss.c")
set(motech_include "$<TARGET_PROPERTY:motech_core,INTERFACE_INCLUDE_DIRECTORIES>")
set_source_files_properties(${damage_packet_units} ${voice_handles_units} ${contact_effect_units} "${game}/DATA/NATIVE/game_values.c" PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
foreach(name damage_packet voice_handles contact_effect)
    add_executable(test_${name} test_${name}.c ${${name}_units} "${game}/DATA/NATIVE/game_values.c")
    rw_warnings(test_${name})
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests" "${motech_include}")
    target_compile_definitions(test_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit. The functions no test calls are dropped with their sections.
    target_compile_options(test_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
        -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(test_${name} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(test_${name} PRIVATE -fsanitize=address,undefined)
    endif()
    if(APPLE)
        target_link_options(test_${name} PRIVATE -Wl,-dead_strip)
    else()
        target_link_options(test_${name} PRIVATE -Wl,--gc-sections)
    endif()
    target_link_libraries(test_${name} PRIVATE rw_modes)
    if(UNIX)
        target_link_libraries(test_${name} PRIVATE m)
    endif()
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# An out of range speed must fail the test, where the sanitizer alone prints it and goes on.
if(RAGE_SANITIZERS)
    target_compile_options(test_contact_effect PRIVATE -fno-sanitize-recover=undefined)
endif()
