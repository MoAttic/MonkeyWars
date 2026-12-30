# Fuzzing and cold spots

`tests/fuzz` holds the libFuzzer programs of the game. They are thin adapters on the fuzz contract of MoTech
(`docs/Fuzzing.md` there), which brings the sanitizers, the runs and the report.

```sh
JOBS=8
sh tools/ci/fuzz-gate.sh build/linux-x86_64-fuzz "$JOBS"
```

- Each program runs for 10 seconds. `-DMOTECH_FUZZ_SECONDS=600` after the jobs makes a long run. One finding fails the gate, and
  its input lies in `fuzz/work/<program>/findings` of the build. Give that path to the program to play it again.
- `documents`, `models`, `pk3`, `saves`, `console` and `cartridge` read bytes that nobody checked. The first byte of an input
  names the reader in all but `pk3` and `console`.
- `match` and `menus` play the real game library with no window and no cartridge. Only what a loaded arena gives is a stand in
  (`tests/fuzz/headless_game.c`).
- `tests/fuzz/seeds/<program>` holds the inputs that every run starts from. An input that broke a promise joins them with the fix.
  No seed holds a byte of a cartridge.
- `fuzz/cold.txt` of the build lists the functions that no input reached whole, and `fuzz/files.txt` the functions and branches
  of each file, those that never ran first. `sh tools/ci/coverage-report.sh <build>` writes the second one again.
