# Modes of a pack arena

An arena entry in the `pack.json` of an [additive pack](Modding.md#additive-packs) lists the modes it is made for in
`modes`. Each word stands at most once. A missing, empty or unknown mode hides the arena, with the reason in the log.

| Word | Mode | Offered by the menus |
|---|---|---|
| `frag` | Blood Lust | Yes |
| `team` | Team Blood Lust | Yes |
| `tag` | Frag Tag | Yes |
| `flag` | Capture the Flag | Yes |
| `monkey` | Ape Tag | No |
| `boss` | None. An arena that lists it alone is offered nowhere | No |

```json
"modes": ["frag", "team", "tag", "flag"]
```

Create Match asks for the mode first. Level Select then shows the arenas of that mode, with those of the packs after the arenas of
the cartridge. Golden Arrow, Last Stand, Color Tag and Arsenal of War need only start points, so every arena takes them. Quickmatch draws the arena for Blood Lust when it lists
that mode, and the attract demo for every offered mode on its list. Quickmatch plays Frag Tag on the arenas of the cartridge
that list it alone, since no other arena has the platforms that free the monkey.

An arena that lists none of `frag`, `team`, `tag` and `flag` is not on Level Select. The log names each listed mode that no menu
offers.

## Capture the Flag

An arena lists `flag` exactly when its `spawns.json` places a flag and its bases. An arena with one and not the other is
hidden, with the reason in the log. [PackArenas.md](PackArenas.md#flag-and-bases) says how to place them.

## Limits

- The stand of the flag and the bases are seen in every mode of the arena, as in the levels of the cartridge. The flag itself
  is there in Capture the Flag alone.
- `spawns.json` cannot place the pads that free the tagged player, so in Frag Tag that player stays the monkey.
