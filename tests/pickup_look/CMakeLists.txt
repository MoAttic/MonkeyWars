# SPDX-License-Identifier: GPL-3.0-or-later
# The looks, the motion and the sounds of the pickups in the real game library, by mode and by theme.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_pickup_look test_pickup_look.c)
rw_warnings(test_pickup_look)
target_include_directories(test_pickup_look PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_pickup_look PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_pickup_look PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_pickup_look PRIVATE rw_engine)
# The test chooses the arena and records the sounds, the models and the lights, so its own calls win over the game's.
target_link_options(test_pickup_look PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME pickup_look COMMAND test_pickup_look)
set_tests_properties(pickup_look PROPERTIES LABELS unit TIMEOUT 10)

# The theme of a pickup from the room of a real Trials run.
add_executable(test_pickup_theme test_pickup_theme.c)
rw_warnings(test_pickup_theme)
target_include_directories(test_pickup_theme PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_pickup_theme PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_pickup_theme PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_pickup_theme PRIVATE rw_engine)
# The test brings the map and the arena and records the sounds, so its own calls win over the game's.
target_link_options(test_pickup_theme PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME pickup_theme COMMAND test_pickup_theme)
set_tests_properties(pickup_theme PROPERTIES LABELS unit TIMEOUT 10)
