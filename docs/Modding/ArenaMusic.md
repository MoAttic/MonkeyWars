# Arena music

Part of [Modding.md](../Modding.md).

An arena entry of `pack.json` may list its own tracks as `music`. Each match start picks one at random and plays it in
a loop. An arena without `music` plays the arena music of the game.

```json
"music": [
  {"path": "music/fixture/yard-1.mid", "gain": 0.5, "fade_ms": 1000},
  {"path": "music/fixture/yard-2.mid", "gain": 0.4, "fade_ms": 1000}
]
```

`gain` is the volume from 0 to 1, and `fade_ms` is how long the track fades out when another follows. A track is a
standard MIDI file. All tracks of a pack play on its own instruments: `data/<pack>/music.bin` holds them in the form of
`data/music/bank.bin` of the game packs, and `audio/<pack>/music/<id>.wav` holds each sample they name, the id as eight
hex digits. An arena with malformed music, or without the MIDI file or instruments, is hidden with its reason.
