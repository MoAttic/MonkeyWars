# Mod pack standard

This is the standard of a mod pack that adds characters, weapons or levels, for modders and for the authors of importers.
[ModPackWeapons.md](ModPackWeapons.md), [ModPackLevels.md](ModPackLevels.md) and [ModPackScripts.md](ModPackScripts.md) hold the
weapon, the level and the script part.
[Modding.md](Modding.md) says how a player installs packs.

A document of a pack is strict JSON. A field is required unless this standard says optional. An unknown field, a missing one
or a value out of range is refused, and the reason on stderr names the file.

## The pack

A pack is one stored (uncompressed) ZIP archive, alone in its folder: `packs/<pack>/<pack>.modpak` for original work that
may be shared, or `<pack>.rompack` for one made from a cartridge of the player. The second part of every path in the
archive is the pack id.

| File | Content |
|---|---|
| `data/<pack>/pack.json` | the envelope, `motech.pack/1` |
| `data/<pack>/cues.json` | the sounds of every character, level and weapon, `motech.cues/1` |
| `data/<pack>/music.bin` | optional, the instruments of the level music |
| `data/<pack>/trials/<id>.json` | optional, a campaign, `monkeywars.trials/1` |
| `models/`, `images/`, `textures/`, `audio/`, `music/`, each with `<pack>/` | `.glb`, `.png`, `.png`, `.wav`, `.mid` |
| `levels/<pack>/<level>/` | the files of one level |

`pack.json` holds exactly `schema`, `id`, `kind` (`modpak` or `rompack`), `title` and `content`. `content` holds the lists
`characters`, `arenas`, `weapons` and `ammo_pools`, which may be empty and have no fixed length, and the optional `unlocks` and
`earned_only`. A list beside `content`, or one that is not named here, refuses the pack. An entry of `ammo_pools` holds the rounds of
several weapons, see [ModPackWeapons.md](ModPackWeapons.md#ammunition-pools). A wrong one refuses the pack.

An id holds `a-z`, `0-9`, `_` and `-`, starts with a letter or a digit and has at most 64 characters. Each entry of the first
three lists has an `id`, a `title` of at most 39 bytes and an `order` from 0 to 65535, its own place in the menu. An entry that is
malformed, misses a file, shares its id or order with an earlier one or does not load is hidden alone.

`unlocks` closes entries of the pack until the player has done a step. A pack without it is open as a whole.

```json
"content": {"unlocks": [{"id": "first", "title": "Win a match", "needs": {"of": "wins", "count": 1},
                         "opens": [{"list": "weapons", "id": "zapper"}]}]}
```

`of` is `wins`, `frags` or `matches`. The optional `after` in `needs` names an earlier step. Each list keeps one entry open.

## Sounds

The cue table answers for every character, level and weapon. A cue has one or more rows in `cues`, or its name stands in
`missing` when it is silent by intent.

```json
{
  "schema": "motech.cues/1", "pack": "fixture",
  "owners": [{"owner": {"kind": "weapon", "id": "zapper"},
              "missing": ["raise", "lower", "alt_fire", "reload", "empty", "charge", "spin_up", "flight", "explode", "pickup"]}],
  "cues": [
    {"owner": {"kind": "weapon", "id": "zapper"}, "cue": "fire", "pick": "random", "path": "audio/fixture/fire.wav",
     "gain": 1, "falloff": 1, "loop": false, "loop_start": 0, "loop_end": 0, "cents": 0, "swing_base": 0, "swing_reach": 0},
    {"owner": {"kind": "weapon", "id": "zapper"}, "cue": "impact", "pick": "random", "path": "audio/fixture/hit.wav",
     "gain": 1, "falloff": 1, "loop": false, "loop_start": 0, "loop_end": 0, "cents": 0, "swing_base": 0, "swing_reach": 0}
  ]
}
```

| Owner kind | Cues |
|---|---|
| `character` | `footstep` `jump` `land` `swim` `splash` `pain` `death` `gib` `select` `attack`, and the optional `quip` and `enemy_spot` |
| `level` | `ambient` `water` `door` `lift` `portal` `pickup` `hazard` |
| `weapon` | `raise` `lower` `fire` `alt_fire` `reload` `empty` `charge` `spin_up` `flight` `impact` `explode` `pickup` |

`pick` is `random` or `cycle`, one for all rows of a cue. `gain` runs from 0 to 4 and `falloff` from 0 (steep) over 1 and 2 to
3 (the same everywhere) and 4 (never heard at a place). `cents` is the pitch, and a start adds `swing_base` and a random part
of `swing_reach`.

### The sounds of a character

Every character has the same ten cues, and the game plays them by name alone.

| Cue | When it plays |
|---|---|
| `footstep` | once for each stride on the ground |
| `jump`, `land` | as a jump starts, and as it ends on the ground |
| `swim`, `splash` | at a stroke, and as the body enters or leaves the water |
| `pain`, `death` | at a hit that hurts, and at the end |
| `gib` | as the body comes apart |
| `select` | as a player chooses the character |
| `attack` | at the first shot or blow after a pause of 0.75 seconds |

A `swim`, `splash` or `gib` in `missing` leaves the sound of the arena, which all fighters share. Any other one is silent.

MELEE BATTLE CRIES rules the `attack` cue of a melee weapon. With COMBAT it plays when a blow hits, and now and then as a
melee attacker sights an enemy: a chance of 0.4, by the view and the 2 seconds of `enemy_spot` below. A `quip` or
`enemy_spot` that falls due is said instead. One pause holds all of them back, 4 seconds after a battle cry. With ORIGINAL it
plays at the first blow, and with OFF not at all.

Two more cues are lines that a character says now and then. A character may have either, both or none.

| Cue | When it plays |
|---|---|
| `quip` | as a fight begins: an enemy comes into view after none was for 2 seconds |
| `enemy_spot` | as an enemy comes into view, each one of a fight |

Both follow one rule for human players and bots: the same view, the same walls, the same chance and the same cooldown.

An enemy is in view within 45 degrees of the heading, up to the end of sight and behind no wall. A cloaked one is not. One that
stays in view is spotted once, and again after it was out of view for 2 seconds. `s_voicevolume` scales `enemy_spot`.

A player hears the sounds of their own character centered and at full strength. Every other player hears them at the place of
the character.

The `quip` member of the owner entry says how often, for both cues, and the rows hold the lines. An owner without a line leaves
it out. Neither cue ever stands in `missing`.

```json
{"owner": {"kind": "character", "id": "scout"}, "missing": [], "quip": {"chance": 0.3, "cooldown": 20}}
```

`chance` is over 0 and at most 1, one draw for each enemy that comes into view. A character with both cues says one of
them as a fight begins, each as likely as the other. `cooldown` is 0 to 3600 seconds between two lines of a fighter, whichever
cue they are from.

## Space and scale

Every file is right handed with y up, as glTF is. What faces +z has its left hand at +x. A turn is a unit quaternion
`x y z w`. Characters and levels each have a metre of their own.

| Files | World units in a metre | A standing fighter |
|---|---|---|
| characters, and weapons in the hand | 100 | near 1.8 m |
| levels, and all that flies or reaches through one | 50 | 3.6864 m, which is 184.32 units |

A model is a glTF binary file of triangles with indices and at most 65536 vertices. A material has `extras.prim` and
`extras.env`, two colours of four bytes, where `[255,255,255,255]` and `[0,0,0,255]` show a texture as it is. A textured one
names its picture by `uri`, a pack path, and has `extras.variations`, a list that starts with that path, and
`extras.frame_ticks`, the game frames each picture shows. A primitive of a skinned model has `extras.bone`, its joint.

## Character mods

An entry of `characters` has `model`, `moves` (the clips it brings), the optional `portrait` and the optional `preview` with
`yaw`, `zoom`, `right` and `up`. [PackCharacters.md](PackCharacters.md) explains them and says who offers the character.

| File | Schema | Content |
|---|---|---|
| `models/<pack>/<character>.glb` | glTF | mesh, skin and materials |
| `data/<pack>/<character>/rig.json` | `motech.rig/1` | joints, sockets, the `upper` mask |
| `data/<pack>/<character>/clips.json` | `motech.clips/1` | the rows of the clips, whose `tracks` hold the keys |
| `data/<pack>/<character>/ragdoll.json` | `motech.ragdoll/1` | the bones that fall, see [Ragdolls.md](Ragdolls.md) |

- Sockets, required: `tag_weapon`, `tag_muzzle`, `tag_head`, `tag_chest`, `tag_flag`. Mask `upper`. `tag_weapon` is in the
  right palm, +z along the barrel, +y up. It holds all weapons.
- Clips: `portrait`, `idle_breath`, `run`, `run_back`, `strafe_left`, `strafe_right`, `jump`, `climb`, `swim_idle`,
  `swim_forward`, `shoot`, `swing`, `stab`, `throw`, `pain`, `death`. A character that lacks one is refused.
- Tracks: `MTCL`, then the version 1, the joint count and the clip count as little endian 32 bit words. At the `offset` of a
  clip stand its frames, each with seven 32 bit floats for every joint: place `x y z` and turn `x y z w` in the space of the
  parent.

## Trials

A campaign is authored: its rooms play the arenas of a game in a fixed order, with the bosses and mechanisms of its story.
A pack brings one in the form of [monkeywars.trials/1](../code/assets/schemas/monkeywars.trials.1.schema.json). The game
checks it at the start and does not offer it: the Trials list shows The Arena and The Netherscape alone. The Netherscape is an
endless climb that mixes the arenas, fighters and weapons of all packs at random.

## Before a pack ships

1. The archive is stored, and every path has the pack id as its second part.
2. The cue table answers for every character, level and weapon.
3. A weapon points along the barrel of a base weapon in every hand, and its turning model fits its row.
4. Bots walk to every item of a level.
5. The game starts with no line about the pack on stderr.
