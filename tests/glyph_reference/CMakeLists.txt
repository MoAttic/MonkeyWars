# SPDX-License-Identifier: GPL-3.0-or-later
# A menu glyph's pixels: a CPU reference of the clean sampling, the drop shadow and the blend, checked against pixels the
# interpreter drew once (glyph_golden.h). No renderer runs in this test, so it outlives the interpreter and is the target a
# native glyph draw has to match.
add_executable(test_glyph_reference test_glyph_reference.cpp)
target_include_directories(test_glyph_reference PRIVATE ../../shim ../../code)
target_compile_options(test_glyph_reference PRIVATE -Wall -Wextra -Werror)
add_test(NAME glyph_reference COMMAND test_glyph_reference)
set_tests_properties(glyph_reference PROPERTIES LABELS unit)
