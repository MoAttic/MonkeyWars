# SPDX-License-Identifier: GPL-3.0-or-later
# The collision response an actor moves with. The real mover runs over state rows laid out as the game tables are, with a
# recorded collision solver. The functions the test does not reach are dropped with their sections.
set(mover "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE/INSTANCE/GOBJINST/GOBJINST/GAMEOBJECT_LOADMODEL.c")
set_source_files_properties("${mover}" PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_state_response test_state_response.c "${mover}")
target_include_directories(test_state_response PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_state_response PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_state_response PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG -fno-strict-aliasing
    -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
# The scene headers name the pack types of the engine.
target_link_libraries(test_state_response PRIVATE motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(test_state_response PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_state_response PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_state_response PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_state_response PRIVATE -Wl,--gc-sections)
endif()
if(UNIX)
    target_link_libraries(test_state_response PRIVATE m)
endif()
add_test(NAME state_response COMMAND test_state_response)
set_tests_properties(state_response PROPERTIES LABELS unit TIMEOUT 10)
