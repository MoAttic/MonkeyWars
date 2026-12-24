# SPDX-License-Identifier: GPL-3.0-or-later
# The budgets of the random join rewards. The real join units run over the real budget, tier and name tables.
# The functions and globals the test does not reach are dropped with their sections.
set(game "${PROJECT_SOURCE_DIR}/code/game/src")
set(units "${game}/FRONTEND/JOIN/JOIN_RANDOMIZEJOINREQUESTENTRIES.c" "${game}/FRONTEND/JOIN/JOIN_CYCLEJOINREQUESTRANK.c"
    "${game}/FRONTEND/JOIN/JOIN_GETJOINREQUESTRANK.c" "${game}/DATA/FRONTEND/I/CONSTANTS/G_REWARDITEMTIERS.c"
    "${game}/DATA/NATIVE/resident.c")
set_source_files_properties(${units} PROPERTIES
    INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/code/game/include"
    COMPILE_OPTIONS "-w;${RAGE_ORIGINAL_C_WARNING_FLAGS}")
add_executable(test_join_reward_budgets test_join_reward_budgets.c ${units})
target_include_directories(test_join_reward_budgets PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_join_reward_budgets PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_join_reward_budgets PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -fno-strict-aliasing -ffunction-sections -fdata-sections -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
# The scene headers name the pack types of the engine.
target_link_libraries(test_join_reward_budgets PRIVATE motech_pack)
if(RAGE_SANITIZERS)
    target_compile_options(test_join_reward_budgets PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all
        -fno-omit-frame-pointer)
    target_link_options(test_join_reward_budgets PRIVATE -fsanitize=address,undefined)
endif()
if(APPLE)
    target_link_options(test_join_reward_budgets PRIVATE -Wl,-dead_strip)
else()
    target_link_options(test_join_reward_budgets PRIVATE -Wl,--gc-sections)
endif()
add_test(NAME join_reward_budgets COMMAND test_join_reward_budgets)
set_tests_properties(join_reward_budgets PROPERTIES LABELS unit TIMEOUT 10)
