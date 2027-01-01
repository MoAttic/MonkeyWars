# SPDX-License-Identifier: GPL-3.0-or-later
# The timers that count calls last as long at 30, 60, 120 and 144 ticks a second, over the real game library. What
# surrounds a timer is wrapped at link time, and only GNU compatible ELF linkers can wrap a symbol.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT TARGET rw_engine)
    return()
endif()

set(target test_timer_rates)
add_executable(${target} ${target}.c)
rw_warnings(${target})
target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(${target} PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(${target} PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
target_link_libraries(${target} PRIVATE rw_engine)
foreach(seam Cinema_IsSequenceActive Graphu64_NextRandom Gobjinst_GetActorHeight Gobjinst_TransformVectorByActorAim
        Playerai_ApplyDamagePacket)
    target_link_options(${target} PRIVATE "LINKER:--wrap=${seam}")
endforeach()
foreach(timer wait prop_fade drain swelling blink)
    add_test(NAME timer_rates_${timer} COMMAND ${target} ${timer})
    set_tests_properties(timer_rates_${timer} PROPERTIES LABELS unit TIMEOUT 10)
endforeach()
