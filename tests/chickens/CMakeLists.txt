# SPDX-License-Identifier: GPL-3.0-or-later
# The wandering chickens: the real unit over a faked world, resource cache, sound and particles.
if(NOT TARGET motech_core)
    return()
endif()
set(chicken_unit "${PROJECT_SOURCE_DIR}/code/game/src/AI/CHICKEN/CHICKEN.c")
set(crowd_unit "${PROJECT_SOURCE_DIR}/code/game/src/FIGHTER/SPAWN_CROWD.c")
set_source_files_properties("${chicken_unit}" "${crowd_unit}" PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_chickens test_chickens.c "${chicken_unit}" "${crowd_unit}" "${PROJECT_SOURCE_DIR}/code/qcommon/com_note.c")
target_include_directories(test_chickens PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_chickens PRIVATE ${RAGE_GAME_DEFINITIONS})
target_compile_features(test_chickens PRIVATE c_std_23)
target_compile_options(test_chickens PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -ffunction-sections -fdata-sections
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_chickens PRIVATE motech_core motech_render motech_pack shimmy m)
if(RAGE_SANITIZERS)
    target_compile_options(test_chickens PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_chickens PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_chickens PRIVATE -Wl,--gc-sections)
add_test(NAME chickens COMMAND test_chickens)
set_tests_properties(chickens PROPERTIES LABELS unit TIMEOUT 10)
