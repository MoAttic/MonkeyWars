# Fuzzing and cold spots

`tests/fuzz` holds the libFuzzer programs of the game. They are thin adapters on the fuzz contract of MoTech
(`tests/harness/fuzz.h`, `cmake/MoTechFuzz.cmake`, `MOTECH_FUZZ=ON`, `docs/Fuzzing.md` there), which brings the sanitizers,
the runs and the report. Fuzz targets are a local on-demand unit test class and do not run in CI.

```sh
JOBS=8
cmake --preset linux-x86_64-fuzz -B build/linux-x86_64-fuzz
cmake --build build/linux-x86_64-fuzz --parallel "$JOBS" --target motech_fuzz_cold
sh tools/ci/coverage-report.sh build/linux-x86_64-fuzz
```

- Each program runs for 10 seconds. `-DMOTECH_FUZZ_SECONDS=600` on configure makes a long run. One finding fails the run, and
  its input lies in `fuzz/work/<program>/findings` of the build. Give that path to the program to play it again.
- `documents`, `models`, `pk3`, `saves`, `console` and `cartridge` read bytes that nobody checked. The first byte of an input
  names the reader in all but `pk3` and `console`.
- `match` and `menus` play the real game library with no window and no cartridge. Only what a loaded arena gives is a stand in
  (`tests/fuzz/headless_game.c`).
- `tests/fuzz/seeds/<program>` holds the inputs that every run starts from. An input that broke a promise joins them with the fix.
  No seed holds a byte of a cartridge.
- `fuzz/cold.txt` of the build lists the functions that no input reached whole, and `fuzz/files.txt` the functions and branches
  of each file, those that never ran first. `sh tools/ci/coverage-report.sh <build>` writes the second one again.
