# Weapon mods

The weapon part of the [mod pack standard](ModPackStandard.md). An entry of `weapons` in `pack.json` names one document:

```json
{"id": "zapper", "title": "Zapper", "order": 1, "weapon": "data/fixture/zapper/weapon.json"}
```

`weapon.json` is `motech.weapon/1`. Its JSON Schema, with the span of every number, is
[motech.weapon.1.schema.json](../code/assets/schemas/motech.weapon.1.schema.json). The weapon is offered on the Weapon
Loadout page, drawn by Quickmatch and carried by bots. Its sounds stand in the cue table under the owner kind `weapon`.

The fields of `motech.weapon/1` are frozen for 1.1. No field or word that adds firing behavior joins them. `attack` changes how the
body of a fighter moves and nothing about a hit.

An optional field without a value is left out. `null` stands for nothing and is refused. A weapon without rounds has the
`ammo_pool` `none`, not a missing one.

## Models and pictures

| Field | Content |
|---|---|
| `high` | the weapon before the eye, see [First person](#first-person) |
| `low` | optional, the same in low detail, else `high` |
| `model_world` | the model in the hand and at a pickup, without a skin. Its origin is the grip on `tag_weapon`, its barrel points along +z and its top along +y |
| `muzzle_world` | the end of the barrel of `model_world` |
| `pickup_pose` | how `model_world` lies at a pickup |
| `menu_model` | optional, the turning model of the menus, without a skin, else `model_world` |
| `icon` | the picture of the loadout slot, the weapon wheel, the pause page and the ammunition counter |
| `alt_icon`, `ammo_icon` | optional, the wheel in the second mode and the picture beside the count, else `icon` |
| `crosshair` | optional, else the crosshair of the game |

The HUD draws a picture 32 units long on its longer side, whatever its texels.

Lengths of `high`, `low`, `model_world`, `muzzle_world`, `pickup_pose` and `recoil.kick` are metres of a character.
All others are metres of a level: `range`, `splash.radius`, all of `projectile`, `beam.width`, the effect models, the radius of
each light and the ranges of `bot`.

## First person

`high` holds a `model`, a `rig` and `clips`. `low` holds the same three for a lighter model, with a rig of its own and the same
clips by name. The game draws `low` when its weapon models are set to low detail, or to the original rule in a split screen.

The `model` is skinned to the joints of its `rig` in their order. `rig` lists the `joints`, each with the place of its `parent`
earlier in the list or -1. `position`, `rotation` and `scale` place the model before the eye, which looks along +z with +x to its left. The shot and its flash leave at `tag_muzzle` along
+z. `tag_eject` is the place and the way (+x) of a case. The game checks it and ejects no case yet.

`clips` names the `tracks`, an `MTCL` file as for a character, and has a row for each clip.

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

## Use

The `kind` of the first mode says how a weapon is used. With `melee`, every mode is `melee`. A `projectile` with a `turn_rate` over 0
is a boomerang: it flies out for half of its `life`, turns back to the one who threw it and is caught. Every mode of it is one.

`suppressed` is `true` for a weapon whose first mode is `hitscan` and whose modes have no `muzzle_fx`, `muzzle_light` or `beam`.

## Ammunition pools

`ammo_pool` names what a weapon draws its rounds from: `none`, a store of the game (`bullets`, `energy` or `explosives`) or a
pool of `pack.json`:

```json
"ammo_pools": [{"id": "arrows", "title": "Arrows", "max": 50, "start": 20, "pickup_amount": 20,
                "kind": "shared", "fallback_pool": "energy"}]
```

| Field | Value |
|---|---|
| `id`, `title` | its name for weapons and for players. `none` and the groups of the table below are taken |
| `max`, `start` | the most rounds, and those a fighter spawns with who holds a weapon of the pool |
| `pickup_amount` | the rounds that a weapon from the arena or an ammunition pickup brings |
| `kind` | `shared` or `power_pickup` |
| `fallback_pool` | `bullets`, `energy` or `explosives`. Ammunition of that store fills the pool too, so its weapons find rounds in every arena |

- A `shared` pool needs a `fallback_pool` and at least two weapons of the pack. The game refuses a pack with only one.
- A `power_pickup` pool has no `fallback_pool`. Its rounds come with its weapons, which lie in the arena. One weapon is enough.
- Two packs may bring one pool when every field of it is the same. Their weapons then share the rounds. The game refuses a
  pack that says something else of a pool, so choose a new id for a pool of your own.

`ammo` holds `magazine`, the rounds between two reloads, and `reload_seconds`, the time of one. Both are 0 for a weapon that
never reloads. With a store of the game it also holds `start` and `pickup`, the rounds a fighter spawns with and those one
pickup gives.

The packs of Turok 1, 2 and 3 use these pools. Name one with the same values to share its rounds:

| `id` | `title` | `max` | `start` | `pickup_amount` | `kind` | `fallback_pool` | Weapons |
|---|---|---|---|---|---|---|---|
| `arrows` | Arrows | 50 | 20 | 20 | `shared` | `energy` | the bows, Crossbow, Harpoon Gun |
| `bio` | Bio | 75 | 30 | 30 | `shared` | `energy` | Tranquilizer Gun, Sunfire Pod, Vampire Gun, Cerebral Burst, Cerebral Possessor |
| `super` | Super | 3 | 1 | 1 | `power_pickup` | | Chronoscepter, Fusion Cannon, Nuke, PSG |
| `cerebral` | Cerebral | 5 | 2 | 2 | `power_pickup` | | Cerebral Bore |
| `mines` | Mines | 3 | 3 | 3 | `power_pickup` | | P.F.M. Layer |

## Groups and keys

`slot_group` says with which weapons a weapon stands on the Weapon Loadout page, and which keys it takes.

| `slot_group` | Keys |
|---|---|
| `bullets` | 1 and 2 |
| `energy`, `thrown`, `melee` | 5 and 6 |
| `explosives` | 4 |
| `power` | 3 and 7 |
| the id of a `shared` pool | those of its `fallback_pool` |
| the id of a `power_pickup` pool | 3 and 7 |

A column of the page shows the weapons of the game first. Those of the packs follow: the group of the game, each pool, `thrown` and
`melee`. The next and the previous weapon walk the keys in their order. `melee` is for a first mode of the kind `melee`,
and `thrown` for `projectile`, `homing` and `explosive`.

A weapon of keys 3 and 7 is in no loadout. It takes turns with the weapon of the game at each weapon pickup of an arena and
leaves when its rounds are too few for a shot. A weapon of a `power_pickup` pool always takes these keys.

## Modes

`modes` holds the first mode and an optional second one, which the weapon mode button turns to.

| Field | Value |
|---|---|
| `kind` | `hitscan`, `projectile`, `beam`, `melee`, `homing` or `explosive` |
| `trigger` | `single` fires once a press, `auto` while held, `spin` while held after `windup`, `charge` as it is let go, with the damage in the share of `windup` that was held |
| `attack` | the move of the body: `swing`, `stab` or `throw`, see [Attacks](#attacks). Without it the mode is a shot |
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
for a boomerang and for `homing`, which follows the foe nearest to its way within 30 degrees and 60 m. `melee` is a short `range`. The
splash of a weapon never hurts the one who fired it.

A fighter has 100 health points. Keep the feel of the source game and tune the damage to that.

## Attacks

`attack` groups the weapons by how a body uses them. A fighter brings one [move](PackCharacters.md) for each class, so every fighter
uses every weapon of the class, whatever pack each comes from.

| `attack` | Move | For |
|---|---|---|
| `swing` | the weapon sweeps across the body | blades, axes, clubs and claws |
| `stab` | the weapon is thrust ahead | spears and what hurts with its point alone |
| `throw` | the arm goes back over the shoulder and forward | what leaves the hand itself, as a boomerang or a grenade does |

- A `melee` mode is a `swing` or a `stab`, and it has to say which.
- A boomerang is a `throw`. Another `projectile`, `homing` or `explosive` mode may be one. A gun and a bow are not.
- A `hitscan` or `beam` mode has no `attack`.

A move that lasts longer than `interval` plays faster, so it is over by the next attack.

## Bots

A bot picks the weapon between `range_min` and `range_max` of `bot`. `weight` is how often, against its other weapons, which
count 1 each, and 0 is never. `lead` is the share of the way of a moving target that it aims ahead of, from 0 to 1.

A bot that swapped keeps the new weapon for five seconds while it is loaded and the target stands within `range_max`. The option
CLASSIC BOT WEAPON SWAP (`g_botRapidSwap`) turns this off. A bot then draws again as often as on the console, in 21 of 100 choices.
