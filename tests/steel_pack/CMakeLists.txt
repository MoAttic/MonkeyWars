# SPDX-License-Identifier: GPL-3.0-or-later
# The steel cap pack loader against the committed pack and damaged copies of its atlas.json, served by a lent file system.
add_executable(test_steel_pack test_steel_pack.c)
target_include_directories(test_steel_pack PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(test_steel_pack PRIVATE rw_engine)
target_compile_definitions(test_steel_pack PRIVATE UI_ASSET_DIR="${PROJECT_SOURCE_DIR}/code/assets/ui")
rw_warnings(test_steel_pack)
add_test(NAME steel_pack COMMAND test_steel_pack)
set_tests_properties(steel_pack PROPERTIES LABELS unit TIMEOUT 10)
