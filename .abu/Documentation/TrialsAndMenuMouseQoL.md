# Two player Trials, menu highlight and Trials stage marks

How the Trials screens look and answer a mouse, a keyboard and a gamepad.

## Two player layout

Both fighters stand on the left, the first in the upper bay and the second in the lower one, each with its badge rack. The
portraits carry no player tags.

A steel bar across the top of the glass shows the arena of the selected trial, its name and its goal. The mission tree
stands under the bar at 0.815 of its one player size. The map of a run has the same bar.

With one player the lower bay holds the arena.

## Stage marks

[ui_mark.c](../../code/ui/ui_mark.c) draws the marks on the mission tree and the run map in flat stepped blocks,
large enough to read on a television.

| State | Mark |
|---|---|
| Selected | Thick stepped gold corner brackets, and on a round stage a gold ring with a solid gold center and a light behind it |
| Under the pointer | A white ring, or a white frame on a portrait |
| Finished | A solid center on a round stage |
| Locked | No mark. The pictures of the stage are faint |

A portrait keeps its picture and takes the ring as its frame. The gold of the selected stage pulses between 200 and 255 of its
brightness. The white of the pointer does not pulse.

## Pointer on the mission tree and the run map

- Pointing at a stage marks it and leaves the selected stage and the bar as they are.
- The first click selects a stage. A click on the selected stage starts it.
- Over empty space no stage is marked and the selected one stays.
- A key or a pad press removes the pointer mark until the pointer moves again.
- The pointer takes a stage from up to 12 design units past its edge (`TRIAL_SNAP`). Other rows take it from 6.

## Menu highlight

- A menu row takes the highlight when the pointer comes onto it. Over empty space the last row stays lit.
- With no row lit, the first accept only lights the first row. It activates nothing.
