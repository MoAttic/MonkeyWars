# Ragdolls

A fighter that dies leaves a body of its own. The body plays the start of the death animation, flies as the killing hit threw
it and lies where it lands. Its player comes back while the body stays.

## Settings

| Setting | Default | Meaning |
| --- | --- | --- |
| `g_ragdoll` | 1 | 1 turns a death into a ragdoll. 0 plays the death animation alone. |
| `g_corpsefade` | 10 | Seconds a body lies. 0 takes it away when its player comes back, as the cartridge does. -1 leaves it. |

They are on Game Options, General, as Ragdolls and Corpse duration. DutyFree2000 uses the same names.

## Who falls

| Fighter | Ragdoll | Death animation in it |
| --- | --- | --- |
| Pack character | the `ragdoll.json` of the pack | its `death` clip |
| Base character and boss | made as it dies from the bones of its model and the skin it shows | its own animation of the cartridge |

A gibbed fighter, the fighter with the frag tag and Tal Set leave no body. Tal Set rises again.

## How a joint bends

Each bone names the joint of a body that ties it to its parent: `spine`, `neck`, `clavicle`, `shoulder`, `elbow`, `wrist`, `hip`,
`knee`, `ankle` or `tail`. The ragdoll anatomy of MoTech holds how far each goes, so an elbow and a knee bend one way alone and
never past straight. The game has no limit of its own.

The reach counts from the fighter as it stands straight, and never from its idle or its death. A pack character brings that
stance in `rig.json`. A joint of a cartridge model that is not turned lies along the axes of the whole body, so the game stands
it straight by turning none. `code/fighter/doll_cast.c` says which joint is which in the two skeletons that leave a body, the one
of all playable characters and the one of the raptor. A pack character with a joint that no body has does not load.
The drawn axes of the cartridge have z down, since the game draws in the mirror of its models. A skeleton that does not stand on its
feet stops the game.

A joint that stands behind the body it moves, or past it, goes back to that body. As a fall begins, each joint is where the animation
holds the limb. The hand that holds the weapon of a base character has no wrist: its joint is wherever a clip holds the weapon. So that
hand rides on its forearm, and the forearm counts as straight when it goes on along the upper arm.

The animation may take a limb past its reach. The physics then brings it back as the animation lets go.

Each bone of a base character weighs what that part of a body weighs, whatever room its skin takes. The boxes of a base character
take the size the model is drawn at, so a grown fighter falls with larger ones. A side is at
most 4 m long and the middle of a box at most 2 m from its joint. The physics starts no ragdoll much past that.

## On the ground

Each bone falls as the smallest box around the skin it is drawn with, so a limb lies on the floor with its skin. A joint
without skin gets no box. It moves with the largest bone below it, and that bone turns about it: a bare spine moves with the
chest, so the arms hang on the chest and it bends at the waist. A bare joint with nothing below rides on the bone above. The first joint of a cartridge model stands between the feet and
shows nothing. As a body it was a stiff pole under the hips that held them up. The physics
lets a body sink into the floor by up to 2 cm. The level is made of triangles that stop a body from outside alone. A limb
that swings through one is put back on the side of the bone it hangs on.

The bones of a body stop at each other, so a head does not sink into its own back and a folded body lies on its own legs.
Two bones on one joint pass through each other there. So do two that are more than 3 cm in each other as the body
begins, or the physics would throw them apart.

## From the animation to the ragdoll

Up to its release the body plays its death animation exactly, where the cartridge has the dead player, through the air and
past the limits of its joints. There it becomes a ragdoll with the pose and the speed of the animation. The animation still drives it for 0.6 seconds and eases out on a cubic curve, so neither
the place nor the speed jumps. The limb that was struck goes limp in half the time.
By the middle of that curve, 0.3 seconds after the release, the hold on the hips is gone. The weight, the turn and the steps
leave together, and the legs that carried the body give way with them. So nothing keeps a falling body upright. The body
keeps the speed its animation gave it. The arms and the head follow the clip to its end.

After the release the animation holds a body only while one of its limbs is within 10 cm of the ground it stands on. A body
that is let go in the air falls at once.

A dead body has no balance. One that still stands once the hold is gone is tipped, as on a slope that turns once round
in four seconds, until its highest limb is down. One that kneels or sits is tipped too. Without that the physics puts a body that hardly moves to sleep on its feet.

A shove slides a body along in its animation, and it brakes. A hit that lifts it faster than one metre in a second, a wall or a
ceiling that its hips run into and an edge it slides over let go of it before its release. A limb may graze a wall.

A clip carries the hips up to 0.9 m from where the fighter stood. The trunk stops at a wall on that way while the clip plays on. The box
of the hips may be long, as that of the raptor, which also holds its tail. A fighter that dies with its back to a wall has such a box in it,
and the body leaves the wall at 3 metres a second. The joint of the hips tells on which side of a wall a body is, and never the
middle of a box.

Each fall names its clip and the release marks of the game (`FighterFall.clip` and `FighterFall.marks`), and the
`motech_death_stage` of MoTech says in each frame whether the animation still holds the body whole. Each death of a base
character has its own mark, in `code/fighter/death_takes.c`. The `death` clip of a pack character has no mark and gets the
usual 0.4 seconds of MoTech.

## Watching a death animation

`g_deathStage` 1 to 10 shows one death animation of the cartridge from the side, in a match of bots with one camera:

```sh
monkeywars +set g_skipIntro 1 +set g_gibs 0 +set g_deathStage 1 +demo 4 1 4 bloodlust
```

The first bot holds the view and the next three stand in a row and die together, first with the clip alone and then with the
ragdoll. `characters 4,1,5,6` in `autoexec.cfg` picks them. Lines on the screen name the clip and its proposed release. The clips and their releases are in
`code/fighter/death_takes.c`. The row needs 8 m of flat floor, no wall within 1.5 m behind it and an open view. The stage walks
through the places of the bots until one has that, which takes some seconds. CATHEDRAL (4) has it with nothing in the way. The setting holds for one run and is never saved.
The stage stops in a frag tag match, because the tag turns a fighter into the monkey, which has no such animations.

## Parts of a split fighter

`g_gibs` at HIGH or EXTREME splits a fighter into six parts: the torso with the hips, the head, two arms and two legs. The
physics holds each part as a box, turned to where it is the smallest around the skin that is drawn. A shield or a flag that is
in the model and not on the screen is in no box. So a part lies on the floor with its skin.

Where each part is cut is declared for every fighter in its gib sheet: the joints of the part, its bounds and the plane that cuts it
from the torso, all on the fighter as it stands with no joint turned. The planes cut the skin there and the pose bends the result, so
a part is the same in every death. Each cut is closed by a cap with the gib skin of the fighter: flesh in the BLOOD COLOR, or a
picture and a colour of its own. A pack character brings its sheet in [gibs.json](PackCharacters.md#gib-sheet) and stays whole
without one. Nothing guesses a part from the height of a bone.

Every part bleeds from its own wound as it flies, and the torso bleeds from its largest cut. Where a part strikes
the level or comes to rest it leaves a mark of blood. The mark shows the blood sprite of effect 22, the splatter of the
cartridge, with its own texels in the palette of the BLOOD COLOR: as stored for RED, red and green swapped for GREEN. HIGH lays it
at 0.8 of the size that effect gives it and EXTREME at 1.4. EXTREME also drips under each flying part. A machine or CENSORED
MODELS leaves dark oil, which takes the shape of the splatter alone. BLOOD COLOR at NONE and BLOOD at OFF leave no mark. OFF and
ORIGINAL split nobody and leave none, because no blood effect of the cartridge marks the level.

`g_blood` is the amount of blood, the BLOOD row beside BLOOD COLOR (`g_bloodColor`). OFF (0) shows none in any color. ORIGINAL (1)
shows the blood of the cartridge and the marks of the parts, and is where a new setup starts and what RESET TO N64 EXPERIENCE
restores. HIGH (2) adds the blood of every shot that bleeds a fighter: it flies on along the shot to a wall and falls to the
floor behind the fighter, up to 3 m far, and leaves a splatter of 0.6 of the size on each. A shot at a machine leaves oil.

Under Dynamic level lighting every part has a soft contact shadow of its size on the surface under it. With shadows on, every
part also casts a shadow of its own onto floors and walls. The nearest bodies take the shadow tiles of the tier first, so in
a crowded view a far part has its contact shadow alone. Original lighting draws neither.

### The sheets of the base characters

`code/fighter/gib_cast.c` holds one for each body of the cartridge. The 16 bodies of the cast are the first variants of model 174 and
share one skeleton. The raptor is model 176. The Mantid Mites and the monkey of Frag Tag have none, since they never come apart. The
clips move the neck and the jaw of the raptor and the hand that holds the weapon, so the place of every joint is declared too and never
read from a pose.

Each cell gives the vertices of a part and the area of its cut in square units of the model, which stands about 400 units tall. Each
cut is one closed loop. `fighter_unit_gib_cast_rom` holds all of them against the meshes of the five cartridge editions.

| Fighter | Body | Torso | Head | Left arm | Right arm | Left leg | Right leg | Cuts show |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Turok | 1 | 36 | 24 / 525 | 12 / 471 | 15 / 874 | 14 / 996 | 14 / 1405 | flesh |
| Mantid Drone | 3 | 36 | 16 / 525 | 15 / 897 | 16 / 1073 | 15 / 948 | 15 / 883 | flesh |
| Campaigner | 4 | 27 | 23 / 991 | 16 / 883 | 16 / 868 | 16 / 1634 | 16 / 1706 | flesh |
| Fireborn | 5 | 34 | 9 / 2985 | 13 / 887 | 13 / 1876 | 23 / 2204 | 23 / 2229 | ember, ice as Icelord, flesh as Entrail |
| Mantid Soldier | 6 | 38 | 14 / 1073 | 16 / 963 | 15 / 932 | 16 / 903 | 16 / 926 | flesh |
| Adon | 2 | 34 | 22 / 284 | 13 / 306 | 13 / 275 | 16 / 1099 | 16 / 1111 | flesh |
| Lord of the Dead | 7 | 41 | 22 / 1498 | 13 / 900 | 12 / 788 | 17 / 1132 | 17 / 1139 | flesh |
| Elite Guard | 8 | 26 | 28 / 5144 | 9 / 365 | 10 / 798 | 19 / 1478 | 19 / 2051 | flesh, metal with oil as Biobot and Killbot |
| Guardian | 9 | 31 | 24 / 5903 | 15 / 2803 | 16 / 1529 | 19 / 2655 | 19 / 2674 | flesh |
| Juggernaut | 10 | 45 | 9 / 2760 | 15 / 4739 | 16 / 3950 | 19 / 1638 | 19 / 2106 | flesh |
| Oblivion Spawn | 0 | 29 | 12 / 4038 | 18 / 4290 | 15 / 3950 | 19 / 1638 | 19 / 2106 | flesh |
| Bastille | 11 | 57 | 10 / 915 | 15 / 394 | 16 / 646 | 11 / 1155 | 12 / 1253 | metal with oil |
| Syra | 12 | 39 | 20 / 371 | 10 / 425 | 10 / 468 | 19 / 1103 | 19 / 1131 | flesh |
| Symbiont | 13 | 59 | 15 / 962 | 11 / 957 | 11 / 971 | 15 / 1188 | 15 / 1242 | flesh |
| Tal Set | 14 | 33 | 24 / 3991 | 15 / 1486 | 15 / 1487 | 17 / 1567 | 17 / 1699 | flesh |
| Character 15, on no menu | 15 | 27 | 6 / 8818 | 19 / 3894 | 24 / 8051 | 19 / 6829 | 16 / 7772 | flesh |
| Raptor | 176 | 33 | 24 / 286 | 14 / 83 | 15 / 75 | 21 / 449 | 21 / 442 | flesh |

The German cartridge shows a machine in place of Adon and of Syra. Each has a sheet of its own, metal cuts and oil. The other 15
sheets fit both casts.

Vertices are counted once for each place. A head that wears a hood or a collar is cut in front of it.

## What throws a body

`code/fighter/fighter_force.c` holds one row for each effect a weapon fires, for a player and for a bot. A shot throws along
its flight and a blast throws away from its middle and up. The Warhammer throws away from the one who swings: 4.5 metres in a
second for the normal swing and 14 for the big one. A trap, a turret, a barrel and a boss throw as hard as they hurt.

The numbers count for a fighter of 70 kilograms. A boss is heavier and flies less far.

## A body in the match

A body touches the level and other bodies. It stops a projectile, takes its push and shows the hit of flesh. A blast that
goes off there still hurts the living around it. A body does not stop a living fighter. The level under a body is the level
as it stood when the body came near, so a door or a lift that moves later does not carry it.

A hit on a body and a hard strike against the level draw blood, whether it flies or lies. A blast reaches every body around
it, those of the splash of a pack weapon too. A body that meets the floor or a wall at 6 metres a second bleeds there. At
`g_gibs` HIGH and EXTREME it also comes apart: by any explosion, by the Cerebral Bore, once the damage since its death passes
the share of full health that splits a living fighter, or when it strikes the level at 11 (HIGH) or 8.5 (EXTREME) metres a
second. OFF and ORIGINAL keep it whole, as the cartridge never hurts the dead. Its marks follow the `g_gibs` level.

A match holds 128 bodies. A settled one sleeps and costs no time to simulate. As a body goes, those around it wake, so one that
lay on it falls. Past 128 the oldest settled body goes, also
with `g_corpsefade` -1.

## Code

- `code/fighter/fighter_doll.c`: the physics world, over the Physics contract and `motech_character_blend` of MoTech.
- `code/assets/pack_doll.c`: the joints of a body, over `motech/ragdoll_anatomy.h` of MoTech.
- `code/fighter/doll_cast.c`: the skeletons of the cartridge and which joint is which.
- `code/fighter/doll_touch.c`: which bones of one body stop at each other.
- `code/fighter/ragdoll_handoff.c`: the curve and the velocities from an animation to a ragdoll. It knows MoTech types alone.
- `code/fighter/fighter_force.c`: the push of each weapon.
- `code/assets/pack_gibs.c`: the gib sheet, which skin it gives to each part and whether it fits.
- `code/fighter/gib_cast.c`: the sheets of the base characters.
- `code/fighter/gib_split.c` and `code/fighter/gore.c`: the cut of a fighter into parts and the throw of each.
- `code/game/src/FIGHTER/FIGHTER_FALLEN.c`: when a body starts, what throws it, how long it lies and how it is drawn.
