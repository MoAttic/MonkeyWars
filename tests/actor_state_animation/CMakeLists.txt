# SPDX-License-Identifier: GPL-3.0-or-later
# The animation of an actor state. The real unit runs over typed rows. On Linux the program is linked with constant data in
# the executable segment, as the NDK links the Android library below API 29.
set(unit "${PROJECT_SOURCE_DIR}/code/game/src/AI/NAV/ACTOR/ACTOR_UPDATEACTORSTATEANIMATION.c")
set_source_files_properties("${unit}" PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_actor_state_animation test_actor_state_animation.c "${unit}")
target_include_directories(test_actor_state_animation PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_actor_state_animation PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_actor_state_animation PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -fno-strict-aliasing -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
# The scene headers name the pack types of the engine.
target_link_libraries(test_actor_state_animation PRIVATE motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(test_actor_state_animation PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_actor_state_animation PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_actor_state_animation PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_actor_state_animation PRIVATE -Wl,--gc-sections)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_definitions(test_actor_state_animation PRIVATE _GNU_SOURCE MERGED_SEGMENTS)
    if(RAGE_LINKER_LLD)
        target_link_options(test_actor_state_animation PRIVATE -Wl,--no-rosegment)
    else()
        target_link_options(test_actor_state_animation PRIVATE -Wl,-z,noseparate-code)
    endif()
endif()
add_test(NAME actor_state_animation COMMAND test_actor_state_animation)
set_tests_properties(actor_state_animation PROPERTIES LABELS unit TIMEOUT 10)
