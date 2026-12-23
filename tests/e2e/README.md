# End-to-end suites

Each suite is a directory `tests/e2e/<suite>` with its own `CMakeLists.txt`. `cmake/test_discovery.cmake` adds it and
labels every test it declares `e2e`. Run them with `ctest -L e2e`.

Unit tests live beside the code they cover, in `code/<subsys>/tests`, and carry the label `unit`. See
`code/renderer/tests/CMakeLists.txt` for the template.
