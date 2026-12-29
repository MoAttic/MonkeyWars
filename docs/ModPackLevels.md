# Level mods

The level part of the [mod pack standard](ModPackStandard.md). All lengths are level metres, 50 world units each.

An entry of `arenas` in `pack.json`:

| Field | Value |
|---|---|
| `id`, `title`, `order` | as for every entry |
| `level` | `levels/<pack>/<id>/level.json` |
| `modes` | the match types the level supports, at least one |
| `portrait` | optional picture |
| `music` | optional tracks with `path`, `gain` (0 to 1) and `fade_ms`. Each match plays one of them in a loop |

[ArenaModes.md](ArenaModes.md) lists the words that `modes` takes.

| File in `levels/<pack>/<level>/` | Schema | Content |
|---|---|---|
| `level.json` | `motech.level/1` | geometry, collision, surfaces, lifts, [ladders, teleporters and springs](PackArenas.md) |
| `level.glb` | glTF | the drawn level |
| `collision.bin` | `MTLM` version 1 | the solid mesh |
| `navmesh.bin` | the bake of MoTech | where a fighter can walk |
| `spawns.json` | `motech.spawns/1` | bounds, starts, items, kill boxes, [flag and bases](PackArenas.md#flag-and-bases) |
| `waypoints.json` | `motech.waypoints/1` | what the bots go for |
| `atmosphere.json`, `lights.json` | `motech.atmosphere/1`, `motech.lights/1` | fog, sky colours, lights |
| `sky.json` | `motech.sky/1` | optional, the sky |
| `light-profile.json`, `baked-light.json`, `baked-light.bin`, `light-probes.bin` | `motech.light-profile/1` and its bake | optional, baked light in place of `lights.json` |
| `camera-tour.json` | `motech.camera-tour/1` | optional, the flight before the match |

## Geometry and scale

Scale a source level by the fighter and not by its own metre. A standing fighter is 3.6864 m tall, has a radius of
0.8192 m and steps up 0.6144 m. A door that the source fighter just fits through has to be that large.

Each drawn node of `level.glb` names `extras.variation`, the number of the picture its materials show, or -1 to run through
all. A node is placed by `matrix` alone, never by `translation`, `rotation` or `scale`, and has at most one parent.

## Collision, surfaces and ladders

`collision.bin` holds `MTLM`, the version 1, the vertex count and the triangle count, then the vertices as three floats, the
triangles as three 32 bit places and one 16 bit surface number for each triangle. `surfaces` in `level.json` says what a
number means.

| Field of a surface | Meaning |
|---|---|
| `solid` | whether it stops a body |
| `water_y` | optional, the height of the water over it |
| `damage` | optional, how much it hurts |
| `climb` | optional, whether a fighter climbs its upright faces |

A surface with another field is refused. [PackArenas.md](PackArenas.md#ladders) says how a ladder is built and how bots
take it.

A lift has a root `node` of the geometry named `lift<n>`, its own `MTLM` in `collision`, two `stops`, a `speed`, the two
times it `rest`s and why it `leaves` each stop. It leaves the first one `timed`, on its own, or `ridden`, once a fighter
stands on it. It leaves the second one `timed`, or `empty`, once nobody stands on it. A lift with a rest of 0 that is `timed`
at both stops never stands still.

## Navigation

Bake `navmesh.bin` for the full hull: height 3.6864 m (184.32 units), radius 0.8192 m, step 0.6144 m and slope 45 degrees. A
bake for half that height leads bots under beams that they do not fit under. A bake belongs to one `collision.bin`.

`spawns.json` holds 6 to 64 `starts`, at most 256 `items` of the kinds `weapon`, `ammo` and `health` with the `seconds` until they
return, and at most 32 `kill` boxes. The items of a kind take the items of the game in turn, and the open `power` weapons of
all packs take turns at the weapon items. `waypoints.json` holds points of the kinds `item`, `sight`, `cover`, `roam` and
`swim`. A level with water needs swim points.

## Light and fog

`lights.json` and `atmosphere.json` are needed together. The first holds the rigs `authentic` and `dynamic`. The second holds
`fog` with `color`, `near` and `far`, the `sky` colours, the texture `sampling` and `underwater`, a second fog that a level with
water must have. [Modding.md](Modding.md#level-lighting-overlays) says how the game balances them.

## Flyover tour

`camera-tour.json` holds `loop` and two or more `keys`, each with `seconds`, `position` and `target`. A key with `"cut": true`
starts there without a flight. A level without the file goes straight to the match.
