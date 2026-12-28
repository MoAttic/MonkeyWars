# Pack characters

A character of an [additive pack](Modding.md#additive-packs) is named `<pack>:<character>`, such as `fixture:scout`.
Their number has no fixed limit. On character select they fill the squares of the locked base characters, left to right
and top to bottom, then columns of six after the grid. An unlocked base character always has its own square, and the
pack characters move on to the squares left. A character is read when first shown or played.
It is a look on base character 1, whose speed, health, hit boxes and weapons it has. Quickmatch, the console, the demo,
the attract demo, the bot page, matches set up by hand and The Catacombs offer it. A campaign of the Trials is played with
its own fighters: The Arena with the base characters, a pack campaign with those of its pack. The others stand grey there.
The random draw keeps to the base characters. Quickmatch and the attract demo also draw the pack arenas that
[list the mode](ArenaModes.md).

`pack.json` gives each character a title, its menu place (`order`), a model and the names of its moves. A portrait
picture is optional, and so is `preview`, which adjusts the 3D view on character select, cropped to head and chest.
`yaw` turns it -180 to 180 degrees (more faces right), `zoom` from 0.5 to 3 scales that crop (1 is the game's) with the
top in place, and `right` and `up` move it -0.5 to 0.5 of the view, as in `"preview": {"yaw": -10, "zoom": 1.2}`.

`"boss": true` keeps a character out of every menu and draw, as the body of a [boss](PackBosses.md) alone.

A pack may list weapons and unlock steps. A step names what to count (wins, frags or matches) and the entries of its
own pack that it opens. A pack without steps is open as a whole. With steps,
**Options -> Cheats** holds **Unlock All Characters** and **Unlock All Weapons** on the tab of the pack, both on until the
player turns them off. `"earned_only": ["characters"]` beside `unlocks` takes that switch away for a list, so only its steps
open it.

Beside the model a character has a rig (`motech.rig/2`), clips (`motech.clips/1`) and a ragdoll (`motech.ragdoll/3`).
The joints of the rig stand straight, with the head up and the face to +z. Each ragdoll bone names its joint of a body, such as
`knee`, and gets a box around the skin it carries. [Ragdolls](Ragdolls.md) says how a body falls. The named
moves are `portrait`, `idle_breath`, `run`, `run_back`, `strafe_left`, `strafe_right`, `jump`, `climb`, `swim_idle`,
`swim_forward`, `shoot`, `pain` and `death`. `portrait` is the preview's move. A source move without a name is `move-`
and four digits. A character that lacks a named move holds its first one.

All files are right handed with y up, as glTF is: the character faces +z, its left hand at +x. The rig has the tags
`tag_weapon`, `tag_muzzle`, `tag_head`, `tag_chest` and `tag_flag`, each with the character's axes in the first frame
of `idle_breath`. `tag_weapon` lies in the right palm: every gun's grip goes there, barrel along +z of the tag and top
along +y. The clips hold that tag level and facing +z, and the game leans the chest to aim up and down. `run`,
`run_back`, `strafe_left` and `strafe_right` share one stride, so all lift the left foot in the same part of the clip.
A character that does not load is hidden and takes no square, and a player who already has it plays on in the base body.
