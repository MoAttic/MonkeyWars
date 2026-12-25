# SPDX-License-Identifier: GPL-3.0-or-later
# The seats: the real FIGHTER_SEAT.c over a cast of one pack character.
add_executable(test_fighter_seat test_fighter_seat.c cast_fake.c
    "${PROJECT_SOURCE_DIR}/code/game/src/FRONTEND/RANDOM/FIGHTER_SEAT.c")
target_compile_features(test_fighter_seat PRIVATE c_std_23)
target_include_directories(test_fighter_seat PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_fighter_seat PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_fighter_seat PRIVATE -fno-strict-aliasing -ffunction-sections -fdata-sections -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_fighter_seat PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_fighter_seat PRIVATE -fsanitize=address,undefined)
endif()
target_link_options(test_fighter_seat PRIVATE -Wl,--gc-sections)
target_link_libraries(test_fighter_seat PRIVATE motech_core)
add_test(NAME fighter_seat COMMAND test_fighter_seat)
set_tests_properties(fighter_seat PROPERTIES LABELS unit TIMEOUT 10)
