# SPDX-License-Identifier: GPL-3.0-or-later
# The 64 bit static audit: Class 1 (guest globals), Class 3 (unpinned GUEST_SET) and Class 6 (float ABI).
# Each scanner runs in POSIX sh + awk over code/game and fails on a live hit.
add_test(NAME audit64_class1_guest_globals
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/audit_class1_guest_globals.sh" "${PROJECT_SOURCE_DIR}")
add_test(NAME audit64_class3_unpinned_set
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/audit_class3_unpinned_set.sh" "${PROJECT_SOURCE_DIR}")
add_test(NAME audit64_class6_float_abi
    COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/audit_class6_float_abi.sh" "${PROJECT_SOURCE_DIR}"
        --allow "${CMAKE_CURRENT_SOURCE_DIR}/class6-allow.tsv")
set_tests_properties(audit64_class1_guest_globals audit64_class3_unpinned_set audit64_class6_float_abi
    PROPERTIES LABELS unit)
