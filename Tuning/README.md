# Tuning

Every value that changes how the game feels, as text. Save a file while the game runs and
it counts within a quarter of a second. If something in it is wrong, the game keeps the
old numbers and says what to fix.

| File | What's in it |
| --- | --- |
| `default.json` | Values that decide who wins |
| `show.json` | How it looks and sounds: squash, jiggle, camera, dust, thuds. Never changes who wins |
| `presets/*.json` | Only the values that differ from the two files, as `"name": number` |

Each value has its range, its unit and a note. In a downloaded build this folder is
`Sumo/Tuning`. `./Sumo.sh --tuning /full/path` uses another one.

Linked copies (`--host`, `--join`) use fixed numbers instead until online play is built, so
the two can't differ.

To add a value, give it a line in the struct and in `VisitTuning`, in `Core/include/sumo/Sim.h`
or `ShowTuning.h`, and an entry here. A test fails when one is missing.
