# SPDX-License-Identifier: GPL-3.0-or-later
# Both fire modes of every weapon: with ammunition, without it, unlocked and locked. Runs the real game library.
add_executable(test_weapon_fire_matrix test_weapon_fire_matrix.c)
rw_warnings(test_weapon_fire_matrix)
target_include_directories(test_weapon_fire_matrix PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_weapon_fire_matrix PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_weapon_fire_matrix PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_weapon_fire_matrix PRIVATE rw_engine)
# The test counts the models the game hands to the renderer.
target_link_options(test_weapon_fire_matrix PRIVATE "LINKER:--wrap=Geometry_DrawModelResource")
foreach(behaviour primary dry alternate locked short stunned hidden_model spun trigger first_images)
    add_test(NAME weapon_fire_${behaviour} COMMAND test_weapon_fire_matrix ${behaviour})
    set_tests_properties(weapon_fire_${behaviour} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
