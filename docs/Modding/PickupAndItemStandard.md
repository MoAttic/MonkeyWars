# Pickups and items

The standard for how health, ammunition, weapons, powerups, flags and keys look, move and sound (`monkeywars.pickup/1`). A pack
dresses the pickups of the game with its own models. [Modding.md](../Modding.md) is the guide for a modder.

A pack says how a pickup shows and never what it does. The 25 health of every pack gives 25 health, so a theme changes no match.

## The file

`data/<pack>/pickups.json` is optional. A pack without it keeps the look of the game. Its JSON Schema, with the span of every
number, is [monkeywars.pickup.1.schema.json](../../code/assets/schemas/monkeywars.pickup.1.schema.json).

```json
{
  "schema": "monkeywars.pickup/1", "pack": "fixture",
  "pickups": [{
    "id": "health_25", "role": "health",
    "base": {
      "model": "models/fixture/medkit.glb",
      "animation": {"spin": 90, "bob_height": 0.2, "bob_seconds": 2, "scale": 1, "pulse": 0, "pulse_seconds": 0}
    },
    "singleplayer": {
      "model": "models/fixture/medkit_story.glb", "icon": "images/fixture/medkit.png",
      "animation": {"spin": 0, "bob_height": 0, "bob_seconds": 0, "scale": 1, "pulse": 0.1, "pulse_seconds": 1.5},
      "light": {"color": [1, 0.2, 0.1], "radius": 3, "intensity": 1.5}
    }
  }]
}
```

| Member of a look | Content |
|---|---|
| `model` | the 3D model, in metres of a level, y up, with its origin where the pickup stands |
| `icon` | optional, the picture for the HUD. The game reads and checks it. No page draws it yet |
| `animation` | `spin` in degrees a second, the bob, the `scale` and the pulse. All six members are required |
| `light` | optional, the light it throws. It grows as the pickup appears and beats with the pulse |

A look is whole. A mode takes nothing from the base look but the base look itself.

## Which look shows

1. The pack of the theme, with the look of the mode.
2. The pack of the theme, with the base look.
3. The game, by the same two steps.

| Match | Theme | Mode |
|---|---|---|
| Multiplayer in an arena of a pack | that pack | `multiplayer` |
| Multiplayer in an arena of the game | the game | `multiplayer` |
| A room of a Trials map | the pack that themes the floor, else the pack of the arena, else the game | `singleplayer` |
| A Trial of the game | the pack of the arena, else the game | `singleplayer` |

A room takes the pack id of its floor from `TrialsFlow_Theme`. The engine compares ids and knows no pack by name.

## Sounds

Each look is an owner of the kind `pickup` in `data/<pack>/cues.json`. The id of the base look is that of the pickup. The
other two end in `.singleplayer` and `.multiplayer`. An owner answers for three cues, in `cues` or in `missing`.

| Cue | Plays |
|---|---|
| `pickup` | where the fighter stands who takes it |
| `announce` | everywhere, for a rare find |
| `respawn` | where it comes back, in place of the effect of the game |

```json
{"owner": {"kind": "pickup", "id": "health_25.singleplayer"}, "missing": ["announce"]}
```

A cue in `missing` is silent. The `pickup` cue of an arena plays for the pickups that its pack does not dress.

## Pickup ids

| Role | Ids of the game |
|---|---|
| `health` | `health_2` `health_10` `health_10_alternate` `health_15` `health_25` `health_50` `health_full` `health_ultra` |
| `ammo` | `ammo_bullets` `ammo_energy` `ammo_explosives`, each also with `_alternate`, and `ammo_pack_1` to `ammo_pack_16` |
| `weapon` | `weapon_cerebral_bore` `weapon_pfm_mine` `weapon_iron_claw` `weapon_sentry_turret` |
| `powerup` | `invincibility` `plane_walker` `flashlight` `flashlight_battery` `infrared_goggles` `breath_of_life` `eye_of_truth` `leap_of_faith` `whispers` `heart_of_fire` `life_force_1` `life_force_10` `retaliation` `random_power` |
| `flag` | `flag` |
| `key` | `feather_blue` `feather_grey` `feather_brown` `feather_purple` `feather_red` `nuke_part` |
| `armor` | none |

An arena of a pack places these through the items of `spawns.json`:

| Item | Pickups, in turn |
|---|---|
| `health` | `health_25` |
| `ammo` | `ammo_bullets` `ammo_energy` `ammo_explosives` |
| `weapon` | `weapon_cerebral_bore` `weapon_sentry_turret` `weapon_pfm_mine` `weapon_iron_claw` |

A pack may name an id of its own. It is read and checked, and nothing places it yet.

## Refusals

The file is taken whole. A wrong member, a model that is not in the pack, a role that differs from the one of the game, or a look
that the cue table does not answer for refuses the pack, with the file and the reason on stderr. A model that is there and does
not load hides its pickup, and the one of the game shows.

`pickups.json`, pictures and sounds are cosmetic. A model is a gameplay file, as every model is.

## In the code

`code/assets/pack_pickup.c` holds the registry. `pack_pickup_base.c` lists the 55 pickups of the game, which pass the same check as
those of a pack. `code/game/src/PICKUP/PICKUP_LOOK.c` asks it for the match in play. `PICKUP_TABLES.c` keeps the rules: what a
pickup gives and what it says.

A weapon of a pack (`monkeywars.weapon/1`) brings its own model and sound to a weapon pickup, which come before the look of this file.
