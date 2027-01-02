# SPDX-License-Identifier: GPL-3.0-or-later
# The still props of a level from the real game library to the recorded passes, over a fake platform and a fake camera.
if(NOT UNIX OR APPLE)
    return() # the camera seam needs the wrap of the linker
endif()
add_executable(test_still_props test_still_props.c)
rw_warnings(test_still_props)
target_include_directories(test_still_props PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_still_props PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_still_props PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_still_props PRIVATE rw_engine)
target_link_options(test_still_props PRIVATE "LINKER:--wrap=Camera_ActiveViewState")
add_test(NAME still_props COMMAND test_still_props)
set_tests_properties(still_props PROPERTIES LABELS unit TIMEOUT 10)
