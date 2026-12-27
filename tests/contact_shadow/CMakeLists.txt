# SPDX-License-Identifier: GPL-3.0-or-later
# The contact shadows under the two level lightings and over heights. The real unit runs. The lighting mode, the floor,
# the matrix calls and the soft patch are faked.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT TARGET motech_core)
    return()
endif()
set(unit "${PROJECT_SOURCE_DIR}/code/game/src/ENGINE/INSTANCE/SIMPINST/CONTACT_SHADOW.c")
add_executable(test_contact_shadow test_contact_shadow.c "${unit}")
target_compile_features(test_contact_shadow PRIVATE c_std_23)
target_include_directories(test_contact_shadow PRIVATE "${PROJECT_SOURCE_DIR}/code")
target_compile_definitions(test_contact_shadow PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_contact_shadow PRIVATE -fno-strict-aliasing ${RAGE_ORIGINAL_C_WARNING_FLAGS} -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(test_contact_shadow PRIVATE motech_core motech_render m)
add_test(NAME contact_shadow COMMAND test_contact_shadow)
set_tests_properties(contact_shadow PROPERTIES LABELS unit TIMEOUT 10)
