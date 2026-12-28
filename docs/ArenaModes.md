# Modes of a pack arena

An arena entry in the `pack.json` of an [additive pack](Modding.md#additive-packs) lists the modes it is made for in
`modes`. Each word stands at most once. A missing, empty or unknown mode hides the arena, with the reason in the log.

| Word | Mode | Offered by the menus |
|---|---|---|
| `frag` | Blood Lust | Yes |
| `team` | Team Blood Lust | Yes |
| `tag` | Frag Tag | Yes |
| `flag` | Capture the Flag | No |
| `monkey` | Ape Tag | No |
| `boss` | The arena of a story boss | No |

```json
"modes": ["frag", "team", "tag"]
```

After you confirm the arena on Arena Select, a page offers the modes from the list. It also offers Golden Arrow, Last Stand,
Color Tag and Arsenal of War, which need only start points. Quickmatch draws the arena for Blood Lust and Frag Tag when it
lists them, and the attract demo for every offered mode on its list.

An arena that lists none of `frag`, `team` and `tag` is not on Arena Select. The log names each listed mode that no menu
offers.

## Limits

- `spawns.json` cannot place a flag and a base, so Capture the Flag does not start on a pack arena.
- `spawns.json` cannot place the pads that free the tagged player, so in Frag Tag that player stays the monkey.
