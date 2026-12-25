# SPDX-License-Identifier: GPL-3.0-or-later
# Bounds and behaviour of the effect world (code/game/src/FX) and the ammunition tables (code/game/src/WEAPONS).
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set_source_files_properties("${game}/FX/FX_UPDATEANIMATORSCRIPT.c" "${game}/WEAPONS/AMMO/AMMO.c"
    PROPERTIES COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
foreach(name fx_effects fx_animator ammo_tables)
    add_executable(test_${name} test_${name}.c)
    rw_warnings(test_${name})
    target_include_directories(test_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(test_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    if(RAGE_SANITIZERS)
        target_compile_options(test_${name} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(test_${name} PRIVATE -fsanitize=address,undefined)
    endif()
    add_test(NAME ${name} COMMAND test_${name})
    set_tests_properties(${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
# The effect test runs the real game library. The other two run one real unit each.
target_link_libraries(test_fx_effects PRIVATE rw_engine)
target_sources(test_fx_animator PRIVATE "${game}/FX/FX_UPDATEANIMATORSCRIPT.c")
target_link_libraries(test_fx_animator PRIVATE motech_pack)
target_sources(test_ammo_tables PRIVATE "${game}/WEAPONS/AMMO/AMMO.c")
