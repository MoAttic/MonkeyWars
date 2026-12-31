# Weapon modes

How a pack weapon fires. The rest of the document is in [ModPackWeapons.md](ModPackWeapons.md).

## Modes

`modes` holds the first mode and an optional second one. A weapon of two modes says in `second_button` what the second button
does, see [Buttons](#buttons). A weapon of one mode leaves the field out, and a document with two modes without it is refused.

| Field | Value |
|---|---|
| `kind` | `hitscan`, `projectile`, `beam`, `melee`, `homing` or `explosive` |
| `trigger` | `single` fires once a press, `auto` while held, `spin` while held after `windup`, `charge` as it is let go, with the damage in the share of `windup` that was held, `draw` as a [bow](#bows) |
| `attack` | the move of the body: `shot`, `swing`, `stab` or `throw`, see [Attacks](#attacks). Without it the mode is a shot |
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
| `ammo_pool` | the second ammunition of an `ammo_swap`, in the second mode alone |

`projectile`, `homing` and `explosive` need `projectile`, `explosive` needs `splash` and `beam` needs `beam`. `turn_rate` is over 0
for a boomerang and for `homing`, which follows the foe nearest to its way within 30 degrees and 60 m. `melee` is a short `range`. The
splash of a weapon never hurts the one who fired it.

A fighter has 100 health points. Keep the feel of the source game and tune the damage to that.

## Buttons

| `second_button` | Fire button | Second button |
|---|---|---|
| `mode_swap` | the mode in use | a press turns to the other mode |
| `fire` | the first mode | held, it fires the second mode by the `trigger` of that mode |
| `ammo_swap` | the mode in use | a press turns to the other ammunition |

With `fire` the fire button goes first, and a mode that winds up or reloads ends before the other one starts. A second mode
without rounds is not turned to, and a weapon goes back to the first one when the rounds of the second are gone. A bot has the
fire button alone and takes the second mode when the first one is dry.

With `ammo_swap` the second mode is the same weapon with another ammunition, such as the Tek arrows of the Turok bow. Its
`ammo_pool` names a pool of `pack.json` other than that of the weapon, and the document names in `alt_ammo_icon` the picture
beside its count. The weapon draws on ammunition and has no magazine. A fighter spawns with `start` rounds of both pools, and a
weapon from the arena brings `pickup_amount` of both. The rules for the weapons of a pool count this use too.

## Bows

A `trigger` of `draw` belongs to a mode that throws a projectile. Holding the button draws over `windup` seconds and letting go
looses. The share of the draw, from a quarter for a tap up to 1, scales both the damage and the speed of the arrow. The optional
clip `charge` shows the draw and holds its last frame, and the cue `charge` starts with it. A player who is stunned or dies while
drawing drops the draw, and no arrow leaves. The same holds for a `charge`.

## Attacks

`attack` is the move that the body makes as the mode attacks. A fighter brings one [move](PackCharacters.md) for each word, so
every fighter uses every weapon, whatever pack each comes from. A mode of any `kind` may name any of them.

| `attack` | Move | For |
|---|---|---|
| `shot` | the body kicks as from a gun | guns, bows and what is aimed |
| `swing` | the weapon sweeps across the body | blades, axes, clubs and claws |
| `stab` | the weapon is thrust ahead | spears and what hurts with its point alone |
| `throw` | the arm goes back over the shoulder and forward | what leaves the hand itself, as a boomerang or a grenade does |

- A mode without `attack` is a `shot`.
- A `melee` mode and a boomerang have to say their `attack`.
- Each mode of a weapon of two names its own.

A move that lasts longer than `interval` plays faster, so it is over by the next attack.
