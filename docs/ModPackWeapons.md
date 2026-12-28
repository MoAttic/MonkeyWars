# Weapon mods

The weapon part of the [mod pack standard](ModPackStandard.md). An entry of `weapons` in `pack.json` names one document:

```json
{"id": "zapper", "title": "Zapper", "order": 1, "weapon": "data/fixture/zapper/weapon.json"}
```

`weapon.json` is `motech.weapon/1`. Its JSON Schema, with the span of every number, is
[motech.weapon.v1.schema.json](../code/assets/schemas/motech.weapon.v1.schema.json). The weapon is offered on the Weapon
Loadout page, drawn by Quickmatch and carried by bots. Its sounds stand in the cue table under the owner kind `weapon`.

An optional field without a value is left out. `null` stands for nothing and is refused. A weapon without rounds has the
`ammo` class `none`, not a missing `ammo`.

## Models and pictures

| Field | Content |
|---|---|
| `model_1p` | the first person model, skinned to the joints of `rig_1p` in their order |
| `model_3p` | the model in the hand and at a pickup, without a skin. Its origin is the grip on `tag_weapon`, its barrel points along +z and its top along +y |
| `muzzle_3p` | the end of the barrel of `model_3p` |
| `pickup_pose` | how `model_3p` lies at a pickup |
| `menu_model` | optional, the turning model of the menus, without a skin, else `model_3p` |
| `icon` | the picture of the loadout slot, the weapon wheel, the pause page and the ammunition counter |
| `alt_icon`, `ammo_icon` | optional, the wheel in the second mode and the picture beside the count, else `icon` |
| `crosshair` | optional, else the crosshair of the game |

The HUD draws a picture 32 units long on its longer side, whatever its texels.

Lengths of `model_1p`, `rig_1p`, the tracks, `model_3p`, `muzzle_3p`, `pickup_pose` and `recoil.kick` are metres of a character.
All others are metres of a level: `range`, `splash.radius`, all of `projectile`, `beam.width`, the effect models, the radius of
each light and the ranges of `bot`.

## First person

`rig_1p` lists the `joints`, each with the place of its `parent` earlier in the list or -1. `position`, `rotation` and `scale`
place the model before the eye, which looks along +z with +x to its left. The shot and its flash leave at `tag_muzzle` along
+z. `tag_eject` is the place and the way (+x) of a case. The game checks it and ejects no case yet.

`clips_1p` names the `tracks`, an `MTCL` file as for a character, and has a row for each clip.

| Clip | Plays |
|---|---|
| `idle`, `raise`, `lower` | at rest, and as the weapon comes up and goes away |
| `fire` | from each shot on |
| `reload` | over `ammo.reload_seconds`, fitted to that time |
| `empty` | while the rounds of the mode are gone |
| `alt_fire` | optional, from each shot of the second mode, else `fire` |
| `spin_up`, `charge` | optional, while a trigger of that kind winds up |

Two clips may point at the same keys. A clip that does not loop holds its last frame.

## The turning model

The model turns about its own middle on the Weapon Loadout page and on the reward page of a Trial. In `menu_preview`, a
`scale` of 1 fits its longest side to the row, `yaw` is the turn the spin starts from, `pitch` leans it, `y_offset` moves it up in
heights of the row and `spin_speed` is in degrees a second.

## Slots and ammunition

A `slot` of `main` fills keys 1 and 2, `special` keys 5 and 6 and `heavy` key 4. A `power` weapon is in no loadout. It takes
turns with the weapon of the game at each weapon pickup of an arena, goes to key 3 or 7 and leaves with its last round.

| Field of `ammo` | Value |
|---|---|
| `class` | `own` for a store of this weapon alone, `bullets`, `energy` or `explosives` for a store of the game, `none` for no rounds |
| `capacity` | the most rounds of an own store, 0 for every other class |
| `start`, `pickup` | the rounds a fighter spawns with and those one pickup gives |
| `magazine`, `reload_seconds` | the rounds between two reloads and the time of one, both 0 for a weapon that never reloads |

Ammunition packs of an arena fill the stores of the game and not an own store.

## Modes

`modes` holds the first mode and an optional second one, which the weapon mode button turns to.

| Field | Value |
|---|---|
| `kind` | `hitscan`, `projectile`, `beam`, `melee`, `homing` or `explosive` |
| `trigger` | `single` fires once a press, `auto` while held, `spin` while held after `windup`, `charge` as it is let go, with the damage in the share of `windup` that was held |
| `damage` | health points of one pellet or projectile, and of a beam in one `interval` |
| `head_multiplier`, `limb_multiplier` | the factors on the head and on arms and legs |
| `interval`, `windup` | seconds between two shots, and seconds to wind up, 0 for `single` and `auto` |
| `pellets`, `spread` | shots at once and the half angle of their cone in degrees |
| `range`, `cost` | the reach, and the rounds of one shot |
| `recoil` | `pitch` and `yaw` turn the view in degrees, `kick` moves the model back |
| `splash` | optional, `damage` at its middle and the `radius` where it ends. Walls stop it |
| `projectile` | `model` flying along +z, `scale`, `speed`, `gravity`, `life`, `radius`, `bounces`, `turn_rate`, optional `trail` and `light` |
| `beam` | the line of a beam, or the tracer of a hitscan mode |
| `muzzle_fx`, `impact_fx`, `muzzle_light`, `impact_light` | optional models and lights that show for `seconds` |

`projectile`, `homing` and `explosive` need `projectile`, `explosive` needs `splash` and `beam` needs `beam`. `turn_rate` is over 0
for `homing` alone, which follows the foe nearest to its way within 30 degrees and 60 m. `melee` is a short `range`. The
splash of a weapon never hurts the one who fired it.

A fighter has 100 health points. Keep the feel of the source game and tune the damage to that.

## Bots

A bot picks the weapon between `range_min` and `range_max` of `bot`. `weight` is how often, against its other weapons, which
count 1 each, and 0 is never. `lead` is the share of the way of a moving target that it aims ahead of, from 0 to 1.
