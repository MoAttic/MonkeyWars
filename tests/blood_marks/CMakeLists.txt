# SPDX-License-Identifier: GPL-3.0-or-later
# The blood marks of the real game library from the effect pack to the draw, over a made pack and recorded draws.
if(NOT TARGET rw_engine)
    return()
endif()
add_executable(test_blood_marks test_blood_marks.c)
rw_warnings(test_blood_marks)
target_include_directories(test_blood_marks PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_blood_marks PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_blood_marks PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_blood_marks PRIVATE rw_engine)
if(RAGE_SANITIZERS)
    target_compile_options(test_blood_marks PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_blood_marks PRIVATE -fsanitize=address,undefined)
endif()
# The test records the draws and the texture requests, so its own calls win over the game's.
target_link_options(test_blood_marks PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME blood_marks COMMAND test_blood_marks)
set_tests_properties(blood_marks PROPERTIES LABELS unit TIMEOUT 10)
