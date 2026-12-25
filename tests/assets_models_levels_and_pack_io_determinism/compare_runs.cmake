# SPDX-License-Identifier: GPL-3.0-or-later
# Runs the digest matrix in two fresh processes, one heap filled with 0xA5 and one with 0x5A, and compares the output.
foreach(fill a5 5a)
    execute_process(COMMAND "${EXE}" ${fill} OUTPUT_VARIABLE out_${fill} RESULT_VARIABLE status_${fill})
    if(NOT status_${fill} EQUAL 0)
        message(FATAL_ERROR "the digest run with fill ${fill} failed: ${status_${fill}}")
    endif()
endforeach()
if(out_a5 STREQUAL "" OR NOT out_a5 STREQUAL out_5a)
    message(FATAL_ERROR "digests differ between heap fills\n0xA5:\n${out_a5}\n0x5A:\n${out_5a}")
endif()
