# End-to-end suites

Each suite is a directory `tests/e2e/<suite>` with its own `CMakeLists.txt`. `cmake/test_discovery.cmake` adds it and
labels every test it declares `e2e`. Run them with `ctest -L e2e`.

Unit tests live beside the code they cover, in `code/<subsys>/tests`, and carry the label `unit`. See
`code/renderer/tests/CMakeLists.txt` for the template.

The `visual_menus` suite captures every menu screen of the game: First Run, Boot, Main Menu, Trials, Arcade Mode,
Create Match, every Options tab, the Pause Menu and the AI demos. `python3 tests/e2e/visual_menus/capture_every_menu.py
--list` prints the matrix. A capture needs a Wayland host and takes `--sha`, `--bin` and `--rom`, and `--only <group>`
narrows it. It writes labelled 3 column contact sheets and H.264 AAC faststart mp4 files that ffprobe verified. Its unit
test is `ctest -R visual_menus_matrix`.
