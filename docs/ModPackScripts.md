# Pack scripts

The script part of the [mod pack standard](ModPackStandard.md). A script is written in [MoA](https://github.com/MoAttic/MoA) and holds behavior alone. Every number stays in the documents of the pack.

**No match runs a script yet.** `code/assets/pack_moa.h` hosts them and its tests run the scripts of MoAExampleMods. The game still fires each pack weapon with its own code, and a level cannot name a script.

## Files

| File | Object of the script | Modules it may use |
|---|---|---|
| `data/<pack>/scripts/weapons/<script>.bin` | a weapon that a fighter holds | `engine::entity@1` `engine::sound@1` `play::arms@1` |
| `data/<pack>/scripts/levels/<script>.bin` | a placed object of a level | `engine::entity@1` `engine::light@1` `engine::sound@1` `play::mechanism@1` `play::beacon@1` |

- `moa build` makes a `.wasm` file, which a pack holds under the ending `.bin` of its binary files. A pack never brings native code.
- A script has a name of at most 31 bytes. Packs that carry the same bytes share one module.
- A script that uses any other module is refused, and the log names the function.

## Limits

| Limit | Weapon | Level |
|---|---|---|
| Memory pages | 2 | 2 |
| State bytes | 64 | 256 |
| Fuel for one event | 1000 | 2000 |
| Commands for one event | 8 | 16 |

A script that passes a limit or asks for values that its object does not have stops. It keeps its last good state, and the log names its source line.

## Play modules

The tables stand in `code/assets/moa/`. The engine modules come from `plugins/moa` of MoTech.

- `play::arms`: buttons, modes, rounds and the shot of a weapon.
- `play::mechanism`: the way of a lift, the values of a trigger zone and the signal to linked objects.
- `play::beacon`: the values of a flashing light.

A sound of `play_loop` is state and no event. The plugin lists it until `stop`, also after a load or a rollback.

A script starts as it is attached. Attach it inside a tick, or the sounds of its start are not heard.

## Build

MoAttic/MoA is not public yet, so a build leaves the host out and says so. With access, name the preset:

```sh
cmake --preset linux-x86_64-moa-release
```

It sets `RAGE_MOA=ON` and takes the pinned `MoA` from the server that this checkout came from. A source that cannot be read then stops the configure. The scripts come from `MoAExampleMods`, which every build takes.
