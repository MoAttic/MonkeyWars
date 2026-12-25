# SPDX-License-Identifier: GPL-3.0-or-later
# Projectile stepping, blast falloff, effect pools and flare projection of code/game/src give the same digest from memory
# poisoned with different bytes.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(prefix fxdet)
foreach(name projectiles blast pools flare)
    add_executable(test_${prefix}_${name} test_${name}.c)
    rw_warnings(test_${prefix}_${name})
    target_include_directories(test_${prefix}_${name} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(test_${prefix}_${name} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
    # The game headers are older C than the test's own unit.
    target_compile_options(test_${prefix}_${name} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
        -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
    add_test(NAME ${prefix}_${name} COMMAND test_${prefix}_${name})
    set_tests_properties(${prefix}_${name} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()

foreach(name projectiles blast pools)
    target_link_libraries(test_${prefix}_${name} PRIVATE rw_engine)
endforeach()

# The flare test records the sprites, so it builds the two real units itself and drops what it does not reach.
set(units "${game}/CAMERA/GSKY/SKY_DRAWLENSFLARE.c" "${game}/ENGINE/GRAPHU64/GRAPHU64_MATRIXFROMEULERXYZ.c")
set_source_files_properties(${units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
set(flare test_${prefix}_flare)
target_sources(${flare} PRIVATE ${units})
target_compile_options(${flare} PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections)
target_link_libraries(${flare} PRIVATE motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(${flare} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${flare} PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(${flare} PRIVATE -Wl,-dead_strip)
else()
    target_link_options(${flare} PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(${flare} PRIVATE m)
endif()
