# End-to-end suites

Each suite is a directory `tests/e2e/<suite>` with its own `CMakeLists.txt`. `cmake/test_discovery.cmake` adds it and
labels every test it declares `e2e`. Run them with `ctest -L e2e`.

Unit tests live beside the code they cover, in `code/<subsys>/tests`, and carry the label `unit`. See
`code/renderer/tests/CMakeLists.txt` for the template.

## Headless input matrix

`input_matrix` sweeps the MoTech look, pointer, touch and cursor modules over every rate and size of
`tests/test_matrix.h`, including 37 Hz, 984 Hz, 20000x10984, 1337x777 and 419x1999. It needs no window, device or pack.
Run it with `ctest -L e2e_input_matrix`.

`conformance` adds the interpolation cadence, the per seat tuning math and the MonkeyWars seat tuning tables, checked
against the MoTech seat ranges. Run them with `ctest -R '^conformance_(cadence|seat|seat_tune)$'`.

Every expected value is computed from the inputs by a formula: a boolean rule, integer arithmetic on the sizes and rates,
or the geometry of a layout rectangle. No suite holds a table of expected results. All suites are pure ISO C23.
