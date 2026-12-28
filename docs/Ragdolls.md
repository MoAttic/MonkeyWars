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

A gibbed fighter, the fighter with the frag tag and Tal Set leave no body. Tal Set rises again. The joint limits of a base
character count from the pose it dies in, because its model has no rest pose.

The boxes of a base character take the size the model is drawn at, so a grown fighter falls with larger ones. A side is at
most 4 m long and the middle of a box at most 2 m from its joint. The physics starts no ragdoll much past that.

## On the ground

Each bone falls as the smallest box around the skin it is drawn with, so a limb lies on the floor with its skin. A joint
without skin gets no box and rides on the bone it hangs on. The first joint of a cartridge model stands between the feet and
shows nothing. As a body it was a stiff pole under the hips that held them up. The physics
lets a body sink into the floor by up to 2 cm. The level is made of triangles that stop a body from outside alone. A limb
that swings through one is put back on the side of the bone it hangs on.

## From the animation to the ragdoll

The body is a ragdoll from the first frame, and its death animation drives it for one second. For the first 0.4 seconds the
animation holds it whole: the joints follow the clip, and the root follows its height, its turn and its steps. Then the hold
eases out on a cubic curve, so neither the place nor the speed jumps. The limb that was struck goes limp in half the time.
By the middle of that curve, 0.7 seconds after the kill, the hold on the hips is gone. The weight, the turn and the steps
leave together, and the legs that carried the body give way with them. So nothing keeps a falling body upright. The body
keeps the speed its animation gave it. The arms and the head follow the clip to its end.

The animation holds a body only while one of its limbs is within 10 cm of the ground it stands on. A leap or a clip with both
legs drawn up holds nobody, and the body falls at once.

A dead body has no balance. One that still stands once the hold is gone is tipped, as on a slope that turns once round
in four seconds, until its highest limb is down. One that kneels or sits is tipped too. Without that the physics puts a body that hardly moves to sleep on its feet.

A shove slides the held body, which brakes. A hit that lifts it faster than one metre in a second throws it clear at once. It
tumbles freely while its limbs still follow the animation. A fighter that dies in the air falls from the first frame.

Each fall names its release, the time the animation holds the body whole (`FighterFall.release`). The game uses 0.4 seconds.
From the release on the hold eases out over 0.6 seconds, whatever the release is.

## Watching a death animation

`g_deathStage` 1 to 10 shows one death animation of the cartridge from the side, in a match of bots with one camera:

```sh
monkeywars +set g_skipIntro 1 +set g_gibs 0 +set g_deathStage 1 +demo 4 1 4 bloodlust
```

The first bot holds the view and the next three stand in a row and die together, first with the clip alone and then with the
ragdoll. `characters 4,1,5,6` in `autoexec.cfg` picks them. Lines on the screen name the clip and its proposed release. The clips and their releases are in
`code/fighter/death_takes.c`. The row needs 8 m of flat floor. CATHEDRAL (4) has it with nothing in the way. The setting holds for one run and is never saved.
The stage stops in a frag tag match, because the tag turns a fighter into the monkey, which has no such animations.

## Parts of a split fighter

`g_gibs` at HIGH or EXTREME splits a fighter into six parts: the torso with the hips, the head, two arms and two legs. The
physics holds each part as a box, turned to where it is the smallest around the skin that is drawn. A shield or a flag that is
in the model and not on the screen is in no box. So a part lies on the floor with its skin.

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
- `code/fighter/ragdoll_handoff.c`: the curve and the velocities from an animation to a ragdoll. It knows MoTech types alone.
- `code/fighter/fighter_force.c`: the push of each weapon.
- `code/fighter/gib_split.c` and `code/fighter/gore.c`: the cut of a fighter into parts and the throw of each.
- `code/game/src/FIGHTER/FIGHTER_FALLEN.c`: when a body starts, what throws it, how long it lies and how it is drawn.
