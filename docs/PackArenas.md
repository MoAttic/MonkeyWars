# Pack arenas

What the files of an arena of an [additive pack](Modding.md#additive-packs) hold beyond the drawn scene and the solid mesh.

## Arena geometry

Each node with a mesh in an arena's `level.glb` must name `extras.variation`: the number of the image its materials
show, or -1 to run through all. A node is placed by `matrix` alone, never by `translation`, `rotation` or `scale`, and
has at most one parent. A broken node tree hides the arena.

A metre is 50 game units. A fighter is 3.69 metres tall, 1.64 wide and steps up 0.61. Build doors, gaps and stairs for
that body.

## Ladders

A surface of `level.json` with `"climb": true` is a wall to climb: a fighter who walks into an upright face of it climbs,
and steps off over its top. The faces look at the climber, and the floor above ends flush with the top of the ladder.
`ladders` lists the ones that bots take, each with the floor before its foot and the floor behind its head in metres. Both
must lie on the navmesh, or the arena is refused.

```json
"surfaces": [{"solid": true}, {"solid": true, "climb": true}],
"ladders": [{"foot": [4, 0, 2], "head": [4, 6, -1]}]
```

## Teleporters and springs

`teleporters` and `springs` of `level.json` list the pads of an arena, at most 32 of each. The feet of a fighter trigger a
pad inside the box from `low` to `high`, so the box starts a little under the floor. Lengths are in metres. `yaw` is
in radians and counts as in `spawns.json`: 0 looks along -z and 1.57 along -x.

```json
"teleporters": [{"low": [4, -0.5, 4], "high": [6, 1.5, 6], "destination": [25, 6, 5], "yaw": 1.57}],
"springs": [{"low": [4, -0.5, 14], "high": [6, 1.5, 16], "landing": [5, 6, 25], "rise": 0.5}]
```

A teleporter takes a fighter who enters its box to `destination`, looking along `yaw` and at the same speed. A fighter who
arrives or starts in a box has to leave it first, so two teleporters may lead onto each other. For a fighter in the air the
box of a teleporter reaches 5.12 metres higher, the height of a jump: a hop on it does not leave it, and a jump onto it
takes it. A floor over a teleporter is not part of it. The level cue `portal` is
its sound, and an arena without that cue has the teleporter sound of the game.

A spring throws a fighter who stands in its box to `landing`. `rise` is how far the top of the flight stands over the
higher end of it, and is above zero. The game works out the throw from its own gravity and carries the fighter on until it
is down: it steers to the landing at every step, whatever the stick does. So a fighter lands there from any part of the
box, also when a wall beside the spring or a ceiling over it holds it back at first. Further on the top of the flight and 3.69
metres of body need room.

Bots take both, and walk round a pad that they do not want. The floor under the middle of each box and the place a pad
leads to must lie on the navmesh, and that place lies outside the box, or the arena is refused.

## Flag and bases

`flag` and `bases` of `spawns.json` place what [Capture the Flag](ArenaModes.md#capture-the-flag) needs: one flag and 1 to 4
bases, positions in metres on the floor. Both stand together or not at all.

```json
"flag": {"position": [0, 2, -20]},
"bases": [{"position": [-12, 0, 14]}, {"position": [12, 0, 14]}]
```

The flag belongs to nobody. Who reaches it carries it, and scores at any base within 2.46 metres of its position. No base
belongs to a team, so place them equally far from the flag. Bots go for both, so each lies on the navmesh, or the arena is
refused.

## Camera tour

`camera-tour.json` flies the camera before the match. It ends after one pass, or on the click or the confirm that ends the
camera of a cartridge level. A stick or any other button does not end it. The log names its start, `showcase: intro started`.
