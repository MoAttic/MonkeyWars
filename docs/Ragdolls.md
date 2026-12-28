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
ceiling that its trunk runs into and an edge it slides over let go of it before its release. A limb may graze a wall.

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

Every part bleeds from its own wound as it flies, and the torso bleeds from where the first part left it. Where a part strikes
the level or comes to rest it leaves a mark in the colour of BLOOD. EXTREME leaves larger marks than HIGH and also drips under
each flying part. BLOOD at NONE leaves no mark, and a robot or CENSORED MODELS leaves dark oil. OFF and ORIGINAL split nobody
and leave none, because no blood effect of the cartridge marks the level.

Under Dynamic level lighting every part has a soft contact shadow of its size on the surface under it. With shadows on, every
part also casts a shadow of its own onto floors and walls. The nearest bodies take the shadow tiles of the tier first, so in
a crowded view a far part has its contact shadow alone. Original lighting draws neither.

## What throws a body

`code/fighter/fighter_force.c` holds one row for each effect a weapon fires, for a player and for a bot. A shot throws along
its flight and a blast throws away from its middle and up. The Warhammer throws away from the one who swings: 4.5 metres in a
second for the normal swing and 14 for the big one. A trap, a turret, a barrel and a boss throw as hard as they hurt.

The numbers count for a fighter of 70 kilograms. A boss is heavier and flies less far.

## A body in the match

A body touches the level and other bodies. It stops a projectile, takes its push and shows the hit of flesh. A blast that
goes off there still hurts the living around it. A body does not stop a living fighter. The level under a body is the level
as it stood when the body came near, so a door or a lift that moves later does not carry it.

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
- `code/fighter/gib_split.c` and `code/fighter/gore.c`: the cut of a fighter into parts and the throw of each.
- `code/game/src/FIGHTER/FIGHTER_FALLEN.c`: when a body starts, what throws it, how long it lies and how it is drawn.
