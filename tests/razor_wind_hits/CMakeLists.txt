# SPDX-License-Identifier: GPL-3.0-or-later
# A Razor Wind thrown again and again at one fighter. The spawn of an effect, the release of its slot and the box test of a contact
# run as the real units of the game, over a fake effect pack and a stand-in for what they call.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(razor_wind_hits_units "${game}/ENGINE/UNICOL/INSTCOL/INSTCOL_PROCESSENTITYCONTACTS.c"
    "${game}/ENGINE/PARTICLE/GHOT_DISPATCHATTACHMENTEFFECTS_DATA.c" "${game}/ENGINE/PARTICLE/PARTICLE_SPAWNINTERPOLATEDTRAIL.c"
    "${game}/ENGINE/GREGION/GREGION_SHIFTCOLORHUE.c" "${game}/ENGINE/CACHE/LIST/LIST.c" "${game}/DATA/NATIVE/game_values.c")
set(motech_include "$<TARGET_PROPERTY:motech_core,INTERFACE_INCLUDE_DIRECTORIES>")
set_source_files_properties(${razor_wind_hits_units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_razor_wind_hits test_razor_wind_hits.c link_stubs.c ${razor_wind_hits_units})
rw_warnings(test_razor_wind_hits)
target_include_directories(test_razor_wind_hits PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests" "${motech_include}")
target_compile_definitions(test_razor_wind_hits PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit. The functions no test calls are dropped with their sections.
target_compile_options(test_razor_wind_hits PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_razor_wind_hits PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
    target_link_options(test_razor_wind_hits PRIVATE -fsanitize=address,undefined)
else()
    # A bad index stops the test as it stops the program of a player.
    target_compile_options(test_razor_wind_hits PRIVATE -fsanitize=bounds -fsanitize-trap=bounds)
endif()
if(APPLE)
    target_link_options(test_razor_wind_hits PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_razor_wind_hits PRIVATE -Wl,--gc-sections)
endif()
target_link_libraries(test_razor_wind_hits PRIVATE rw_modes)
if(UNIX)
    target_link_libraries(test_razor_wind_hits PRIVATE m)
endif()
add_test(NAME razor_wind_hits COMMAND test_razor_wind_hits)
set_tests_properties(razor_wind_hits PROPERTIES LABELS unit TIMEOUT 10)
