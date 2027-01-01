# Modes of a pack arena

An arena entry in the `pack.json` of an [additive pack](Modding.md#additive-packs) lists the modes it is made for in
`modes`. Each word stands at most once. A missing, empty or unknown mode hides the arena, with the reason in the log.

| Word | Mode | Offered by the menus |
|---|---|---|
| `frag` | Blood Lust | Yes |
| `team` | Team Blood Lust | Yes |
| `tag` | Frag Tag | No |
| `flag` | Capture the Flag | Yes |
| `monkey` | Ape Tag | No |
| `boss` | None. An arena that lists it alone is offered nowhere | No |

```json
"modes": ["frag", "team", "flag"]
```

Create Match asks for the mode first. Level Select then shows the arenas of that mode, with those of the packs after the arenas of
the cartridge. Quickmatch draws the arena for Blood Lust when it lists that mode, and the attract demo for every offered mode on
its list. All three ask the same rule, `Arenas_Count` and `Arenas_Level`.

Frag Tag plays on the six arenas of the cartridge that list it alone. Only they have the pads that free the monkey, and `spawns.json`
cannot place one. Capture the Flag plays on the four of its own list and on the pack arenas with a flag. Both kinds of Blood Lust
need places to start from alone, so they play on every arena of the cartridge.

An arena that lists none of `frag`, `team` and `flag` is not on Level Select. The log names each listed mode that no menu
offers.

## Capture the Flag

An arena lists `flag` exactly when its `spawns.json` places a flag and its bases. An arena with one and not the other is
hidden, with the reason in the log. [PackArenas.md](PackArenas.md#flag-and-bases) says how to place them.

## Objects of one mode

Some objects of an arena belong to one mode. In every other mode they are not seen, and a touch or a link does not wake them.
`code/modes/mode_objects.c` has the one table of them.

| Object | Mode |
|---|---|
| The pad that frees the monkey | Frag Tag |
| The boxed banana and what offers it | Frag Tag |
| The bases | Capture the Flag |
| The flag and its stand | Capture the Flag |
