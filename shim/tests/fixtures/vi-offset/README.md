# VI offset record

The first 310 poll records of `20261103T002939Z-pp-1p-match`, projected to
`k`, `poll`, `vi` and `pad` (page hashes are outside this VI regression).
The parity run used tree 319a19e3 and the recomp oracle from
CakeTaste64 7d6d2ddd.

Both sides start at VI 32 and agree through poll 308 (VI 646). Poll 309
is oracle 647 versus port 648; poll 310 is oracle 649 versus port 650.
The port record is the failing baseline, not output from a corrected build.
This fixture records the defect; fixture agreement alone cannot prove a fix.

Read `vi` from `k: poll` lines in the lockstep JSONL files. A proof must check each input file exists
before parsing and require every requested poll. Build the replay profile
from rig-state rather than a manual story output; oracle stamp pins may
be omitted when testing a private build.

The event and state `.txt` excerpts were captured during a follow-up
investigation. Leading
numbers identify source stream lines. These are diagnostic inputs, not a
passing executable regression. `oracle-state.txt` comes from a separate
hardware-watch replay; do not assume its execution is the combined trace.
