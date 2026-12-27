# Ragdolls

A fighter that dies leaves a body of its own. The body starts in the death animation, flies as the killing hit threw it and
lies where it lands. Its player comes back while the body stays.

## Settings

| Setting | Default | Meaning |
| --- | --- | --- |
| `g_ragdoll` | 1 | 1 turns a death into a ragdoll. 0 plays the death animation alone. |
| `g_corpsefade` | 10 | Seconds a body lies. 0 takes it away when its player comes back, as the cartridge does. -1 leaves it. |
| `g_footik` | 0 | 1 stands the feet of a living pack character on steps and slopes. |

They are on Game, Multiplayer, as Ragdolls, Corpse duration and Foot placement (exp). DutyFree2000 uses the same names.

## Who falls

| Fighter | Ragdoll | Death animation in it | Foot IK |
| --- | --- | --- | --- |
| Pack character | the `ragdoll.json` of the pack | its `death` clip | yes |
| Base character and boss | made as it dies from the hit boxes of its model | its own animation of the cartridge | no |

A gibbed fighter, the fighter with the frag tag and Tal Set leave no body. Tal Set rises again. The joint limits of a base
character count from the pose it dies in, because its model has no rest pose.

The boxes of a base character take the size the model is drawn at, so a grown fighter falls with larger ones. A side is at
most 4 m long and the middle of a box at most 2 m from its joint. The physics starts no ragdoll much past that.

## What throws a body

`code/fighter/fighter_force.c` holds one row for each effect a weapon fires, for a player and for a bot. A shot throws along
its flight and a blast throws away from its middle and up. The Warhammer throws away from the one who swings: 4.5 metres in a
second for the normal swing and 14 for the big one. A trap, a turret, a barrel and a boss throw as hard as they hurt.

The numbers count for a fighter of 70 kilograms. A boss is heavier and flies less far.

## A body in the match

A body touches the level and other bodies. It stops a projectile, takes its push and shows the hit of flesh. A blast that
goes off there still hurts the living around it. A body does not stop a living fighter. The level under a body is the level
as it stood when the body came near, so a door or a lift that moves later does not carry it.

A match holds 128 bodies. A settled one sleeps and costs no time to simulate. Past 128 the oldest settled body goes, also
with `g_corpsefade` -1.

## Code

- `code/fighter/fighter_doll.c`: the physics world, over the Physics contract and `motech_character_blend` of MoTech.
- `code/fighter/fighter_force.c`: the push of each weapon.
- `code/game/src/FIGHTER/FIGHTER_FALLEN.c`: when a body starts, what throws it, how long it lies and how it is drawn.
