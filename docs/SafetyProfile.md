# Safety profile

`cmake/safety.cmake` puts MoTech's safety profile on every target that players run.

- `rage_safety` gives a target the whole profile. Its warnings are errors, with the lifetime, lock and null checks. The original
  game C (`rw_game`) takes it like the hand written code.
- Never turn a warning off for `rw_game` with a `-Wno-` option or a pragma. Correct the code instead.
- A bad array index stops the program with the crash dialog, in player builds too. The tests `bounds_trap_<target>` prove it with the
  flags of each target.
- A sanitizer build reports the index instead of trapping.

Declare a table of unknown length as `items[]`. An array that ends a record as `items[1]` or `items[4]` has exactly that length, and
the entry behind it stops the game. The records of the cartridge hold many such tables, and a unit test seldom reads that far, so
play a match with bots after a change to one.
