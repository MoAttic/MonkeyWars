# Preview models

A [pack character](PackCharacters.md) may have two models. `model` plays the matches. `preview_model` is optional and stands in the bays
of character select in its place, so a game with finer models for its cutscenes shows them there and its matches keep the look and the
cost they had.

```json
"model": "models/mypack/hero.glb",
"preview_model": "models/mypack/hero_high.glb",
"preview_clips": "data/mypack/hero/preview_clips.json"
```

| The entry has | The bay shows | The bay plays |
| --- | --- | --- |
| `model` alone | `model` | `portrait` of `clips.json` |
| `preview_model` too | `preview_model` | `portrait` of `clips.json` |
| `preview_model` and `preview_clips` | `preview_model` | `portrait` of `preview_clips` |

- Both models hang on the one `rig.json`: `preview_model` has the same joints in the same order, bound at the same places. Joints of a
  face or of fingers go into the rig, and `model` may leave them without skin.
- `preview_clips` is a `motech.clips/1` document with `portrait` alone. It needs a `preview_model`. `clips.json` brings all named moves
  as ever, `portrait` too.
- `preview` adjusts the view of what the bay shows. The crop is measured on that model.
- The ragdoll, the gib sheet and the sockets come from the rig and from `model`.
- A file that is named and is not there, or does not fit the rig, hides the character with the reason. The game never shows `model` in
  place of a broken `preview_model`.

The base characters of Rage Wars are no pack characters. Their bays show the portrait models of the cartridge, class 9 numbers 0128 to
0144, and their matches the models of class 11. Nothing here changes them.

## Which model a mod takes

A mod or an import from another game chooses by one rule:

1. Take the full body with the highest fidelity, that of a cutscene too. A bust or a body without limbs is no full body.
2. Take the set of animations with the highest fidelity that shows the named moves.
3. If that body has no such set of its own, lay it on the rig of the character's best set from its game and keep those clips.

The result is `model`. Add a `preview_model` only if the best body cannot play a match, because it costs too much there or because the
match has to look as its game does.
