# Pack characters

A character of an [additive pack](Modding.md#additive-packs) is named `<pack>:<character>`, such as `fixture:scout`.
Their number has no fixed limit. On character select they fill the squares of the locked base characters, left to right
and top to bottom, then columns of six after the grid. An unlocked base character always has its own square, and the
pack characters move on to the squares left. The strap of the consoles, TAB on a keyboard, turns the page through ALL, RAGE
WARS, MELEE ONLY and MODS, which has the pack characters alone, and passes over a category with nobody to choose. A character is
read when first shown or played.
It is a look on base character 1, whose speed, health, hit boxes and weapons it has. Quickmatch, the console, the demo,
the attract demo, the bot page, matches set up by hand and The Netherscape offer it. A campaign of the Trials is played with
its own fighters. The Arena takes the base characters, and pack characters stand faded there. A pack campaign shows those
of its pack alone. The Netherscape shows every unlocked character of the game and of all packs.
The random draw keeps to the base characters. Quickmatch and the attract demo also draw the pack arenas that
[list the mode](ArenaModes.md).

`pack.json` gives each character a title, its menu place (`order`), a model and the names of its moves. A portrait
picture is optional, and so is `preview`, which adjusts the 3D view on character select, cropped to head and chest.
`yaw` turns it -180 to 180 degrees (more faces right), `zoom` from 0.5 to 3 scales that crop (1 is the game's) with the
top in place, and `right` and `up` move it -0.5 to 0.5 of the view, as in `"preview": {"yaw": -10, "zoom": 1.2}`.

## A model for the menu

A character may have two models. `model` plays the matches. `preview_model` is optional and stands in the bays of character select in
its place, so a game with finer models for its cutscenes shows them there and its matches keep the look and the cost they had.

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
- The ragdoll, the gib sheet, the sockets and the hit boxes come from `model`.
- A file that is named and is not there, or does not fit the rig, hides the character with the reason. The game never shows `model` in
  place of a broken `preview_model`.

The sixteen characters of Rage Wars are no pack characters. Their bays show the portrait models of the cartridge, class 9 numbers 0128
to 0144, and their matches the models of class 11. Nothing here changes them.

### Which model a mod takes

A mod or an import from another game chooses by one rule:

1. Take the full body with the highest fidelity, that of a cutscene too. A bust or a body without limbs is no full body.
2. Take the set of animations with the highest fidelity that shows the named moves.
3. If that body has no such set of its own, lay it on the rig of the character's best set from its game and keep those clips.

The result is `model`. Add a `preview_model` only if the best body cannot play a match, because it costs too much there or because the
match has to look as its game does.

## Bosses and unlock steps

`"boss": true` keeps a character out of every menu and draw.

A pack may list weapons and unlock steps. A step names what to count (wins, frags or matches) and the entries of its
own pack that it opens. A pack without steps is open as a whole. With steps,
**Options -> Cheats** holds **Unlock All Characters** and **Unlock All Weapons** on the tab of the pack, both on until the
player turns them off. `"earned_only": ["characters"]` beside `unlocks` in `content` takes that switch away for a list, so only its steps
open it.

## Rig, clips and sockets

Beside the model a character has a rig (`motech.rig/1`), clips (`motech.clips/1`), a ragdoll (`motech.ragdoll/1`) and, if it
may come apart, a gib sheet (`monkeywars.gibs/1`).
The joints of the rig stand straight, with the head up and the face to +z. Each ragdoll bone names its joint of a body, such as
`knee`, and gets a box around the skin it carries. [Ragdolls](Ragdolls.md) says how a body falls. The named
moves are `portrait`, `idle_breath`, `run`, `run_back`, `strafe_left`, `strafe_right`, `jump`, `climb`, `swim_idle`,
`swim_forward`, `shoot`, `swing`, `stab`, `throw`, `pain` and `death`. `portrait` is the preview's move. A source move without a name
is `move-` and four digits. A character that lacks a named move is refused with the name of it.

`shoot` is the kick of a gun and adds to the upper body. `swing`, `stab` and `throw` are whole poses that take the upper body over for
their length and give it back, while the legs go on. The weapon says which of the four an attack plays
([Attacks](ModPackWeaponModes.md#attacks)). A hit falls as the attack starts, so let the blow land within the first fifth of a second.
A fist holds a blade across the hand, so in `swing` the weapon leans 45 degrees from +z of `tag_weapon` toward its +y. In `stab` and
`throw` it stays along +z.

All files are right handed with y up, as glTF is: the character faces +z, its left hand at +x. The rig has the sockets
`tag_weapon`, `tag_muzzle`, `tag_head`, `tag_chest` and `tag_flag`, each with the character's axes in the first frame
of `idle_breath`, and the one mask `upper`, the joints of the body that aims. `tag_weapon` lies in the right palm: every
gun's grip goes there, barrel along +z of the socket and top along +y. The clips hold that socket level and facing +z,
and the game leans the chest to aim up and down. `run`,
`run_back`, `strafe_left` and `strafe_right` share one stride, so all lift the left foot in the same part of the clip.
They run on the spot. The game reads how fast each clip carries the character from the joints at and below its ankles, while
they are within 5 cm of the floor, and plays the stride as fast as the ground goes by. A slow fighter takes shorter steps.
No stride plays faster than its clips were made. A run covers up to 4.6 metres a second and a strafe 5.4, so a clip that carries the
character less far lets the feet slide at full speed.
A foot that stands has to go back evenly, or it slides. A clip under 3 metres a second, or without an ankle, counts as one of 3.
A character that does not load is hidden and takes no square, and a player who already has it plays on as base character 1, by name too.

## Gib sheet

`data/<pack>/<id>/gibs.json` says where `g_gibs` HIGH and EXTREME take the character apart and what the cuts show. A character
without the file never comes apart: it falls whole, or shows the burst of the cartridge after a heavy overkill. A file that does
not fit the model refuses the character with the reason, as every other file does.

```json
{
  "schema": "monkeywars.gibs/1",
  "parts": [
    {"part": "head", "joints": ["head", "jaw"], "low": [-0.2, 1.4, -0.2], "high": [0.2, 2.0, 0.3],
     "point": [0, 1.52, 0], "normal": [0, 1, 0]},
    {"part": "torso", "low": [-0.4, 0.8, -0.3], "high": [0.4, 1.6, 0.3]}
  ],
  "skin": {"texture": "textures/mypack/cut.png", "color": [0.3, 0.0, 0.0], "oil": false}
}
```

The list holds all six parts, each once: `torso`, `head`, `left_arm`, `right_arm`, `left_leg` and `right_leg`. Every number is in
metres in the space of `rig.json`, where the character stands straight, y up, facing +z with its left hand at +x. So one sheet holds
in every pose.

| Member | Meaning |
| --- | --- |
| `joints` | The joints of the rig whose skin makes the part. A joint belongs to one part. The torso takes none, it is the rest. |
| `low`, `high` | The bounds. All skin of the part lies in them. The torso has bounds too. |
| `point`, `normal` | The plane of the cut: a place on it and the way into the part, of length 1. The torso has none. |

A part is the skin beyond its plane that hangs together with the skin of its joints, and the plane cuts every triangle it crosses.
Lay the plane where the neck, the shoulder or the hip is thin, across skin that closes around it, so the cut is one loop. Skin of
the chest over the neck goes with the head, and skin of the head joint under the plane, such as a hood, stays on the torso. Two
parts never share skin, so the planes of the hips meet at the crotch or under it.

`skin` and each of its members are optional. `texture` is a picture of the cut, whose round fills it. It runs from `color` where it
is black to white where it is white, so a picture painted in full takes `[0, 0, 0]`. Without a texture the cut shows flesh round a
bone, and without a color it takes the BLOOD COLOR of the match. The game holds `textures/gibs/flesh.png`, `metal.png` and
`ember.png` for any pack. The color is that of the cut alone, and the marks on the level show the blood of the match. `oil` is for a
machine, whose wounds and marks run with dark oil.
