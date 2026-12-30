# Pack arenas

What the files of an arena of an [additive pack](Modding.md#additive-packs) hold beyond the drawn scene and the solid mesh.

## Arena geometry

Each node with a mesh in an arena's `level.glb` must name `extras.variation`: the number of the image its materials
show, or -1 to run through all. A node is placed by `matrix` alone, never by `translation`, `rotation` or `scale`, and
has at most one parent. A broken node tree hides the arena.

A metre is 50 game units. A fighter is 3.69 metres tall, 1.64 wide and steps up 0.61. Build doors, gaps and stairs for
that body.

## Static arenas

An arena is data only, with no moving or triggering part. It holds geometry, surfaces, light, spawns and a camera tour.

A `level.json` that holds `lifts`, `ladders`, `teleporters`, `springs` or a surface with `climb` is refused. An empty list is
refused too, and so is a `navmesh.bin` with a lift link. Make such a pack again without them.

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
