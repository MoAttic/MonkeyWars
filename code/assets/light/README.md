# The baked light of the levels

Three files for each of the 36 levels of the cartridge. The ROM import turns them into `games/ragewars/ragewars-light.pk3`.

- `NNNN.tiles`: the colour of the light on every wall, and which lamps each spot sees.
- `NNNN.air`: the weak light in the air, 2 metres apart, which lights the fighters.
- `NNNN.json`: the light profile, with our own lamps and how the level shall look.

They lose nothing: the import gives back every byte of the bake. The colours hold the room colours of the cartridge. The files hold no
picture and no outline of a wall. The import takes the walls from the ROM of the player, and refuses a light whose walls or checksums do not
fit.

One set serves every supported edition. `us-rev1`, `us` and `eu-x` share one build of the levels. `eu` has its own build of level 0003 and
`de` of all 36. Those have the same walls in another order, so a file holds the light once and then what differs.

`packaging/native/inst_light_tiles.h` describes the form. The baker is private. Never edit these files by hand. The program names their
digest in the pack it makes, so a player gets a new light pack at the next start after an update.
