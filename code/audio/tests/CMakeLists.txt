# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests of the audio slice. Each finishes in 100 ms and carries the label unit.
foreach(module ring midi mixer voice cues events out)
    add_executable(s_test_${module} test_s_${module}.c)
    target_link_libraries(s_test_${module} PRIVATE rw_audio)
    rw_warnings(s_test_${module})
    add_test(NAME s_test_${module} COMMAND s_test_${module})
    set_tests_properties(s_test_${module} PROPERTIES LABELS unit TIMEOUT 5)
endforeach()
set_tests_properties(s_test_out PROPERTIES TIMEOUT 30)
target_link_libraries(s_test_mixer PRIVATE motech_conformance)
target_link_libraries(s_test_events PRIVATE motech_conformance)
target_sources(s_test_cues PRIVATE "${PROJECT_SOURCE_DIR}/code/qcommon/com_json.c")
target_sources(s_test_events PRIVATE "${PROJECT_SOURCE_DIR}/code/qcommon/com_json.c")
