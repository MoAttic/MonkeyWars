# SPDX-License-Identifier: GPL-3.0-or-later
# Bounds and behaviour of the effect world (code/game/src/FX), over the real game library.
add_executable(test_fx_effects test_fx_effects.c)
rw_warnings(test_fx_effects)
target_include_directories(test_fx_effects PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_fx_effects PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
# The game headers are older C than the test's own unit.
target_compile_options(test_fx_effects PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_fx_effects PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_fx_effects PRIVATE -fsanitize=address,undefined)
endif()
target_link_libraries(test_fx_effects PRIVATE rw_engine)
add_test(NAME fx_effects COMMAND test_fx_effects)
set_tests_properties(fx_effects PROPERTIES LABELS unit TIMEOUT 10)

# A slot of the pool starts clean, through the real spawn and release over a fake effect pack. The test stands in for the
# texture lookup and the voice stop, so its own definitions win over the library's.
add_executable(test_fx_slot_start test_fx_slot_start.c)
rw_warnings(test_fx_slot_start)
target_include_directories(test_fx_slot_start PRIVATE "${PROJECT_SOURCE_DIR}/code" "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(test_fx_slot_start PRIVATE NON_MATCHING VERSION_US_REV1 _LANGUAGE_C)
target_compile_options(test_fx_slot_start PRIVATE -w -Werror=incompatible-pointer-types -UNDEBUG
    -idirafter "${PROJECT_SOURCE_DIR}/code/game/include")
if(RAGE_SANITIZERS)
    target_compile_options(test_fx_slot_start PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(test_fx_slot_start PRIVATE -fsanitize=address,undefined)
endif()
target_link_libraries(test_fx_slot_start PRIVATE rw_engine)
target_link_options(test_fx_slot_start PRIVATE -Wl,--allow-multiple-definition)
add_test(NAME fx_slot_start COMMAND test_fx_slot_start)
set_tests_properties(fx_slot_start PROPERTIES LABELS unit TIMEOUT 10)
