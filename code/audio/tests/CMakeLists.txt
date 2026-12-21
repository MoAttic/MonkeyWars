# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests of the audio slice. Each finishes in 100 ms and carries the label unit.
foreach(module ring midi mixer)
    add_executable(s_test_${module} test_s_${module}.c)
    target_link_libraries(s_test_${module} PRIVATE rw_audio)
    rw_warnings(s_test_${module})
    add_test(NAME s_test_${module} COMMAND s_test_${module})
    set_tests_properties(s_test_${module} PROPERTIES LABELS unit TIMEOUT 5)
endforeach()
target_link_libraries(s_test_mixer PRIVATE motech_conformance)
