# Roadmap

MonkeyWars follows the two-track [CakeUnbakeFramework](https://github.com/MoAttic/CakeUnbakeFramework) roadmap across the matching decompilation ([RageWarsDecomp](https://github.com/MoAttic/RageWarsDecomp)) and this native port repository. Because `RageWarsDecomp` finished all four decomp phases (`100%` byte-exact C across all five regional ROMs), MonkeyWars skipped the intermediate Recomp stage and went directly to an Exact Native Port.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/roadmap-dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="docs/assets/roadmap-light.svg">
    <img src="docs/assets/roadmap-light.svg" alt="MonkeyWars Two-Track Roadmap">
  </picture>
</p>

## Decomp Track: `RageWarsDecomp` (Complete)

- **Phase 0: Blobs First (Done):** `100%` of all five regional cartridges (DE, EU, EU-X, US, US Rev1) mapped into named spans with asset banks decoded and verified.
- **Phase 1: Map (Done):** `100%` of functions, code, and loaded data units mapped across every regional build.
- **Phase 2: Recreate (Done):** Authentic studio C with `0` guard hits, `0` data debt, `0` `Leftover/` files, and a mirrored code wiki under `docs/`.
- **Phase 3: Proof (Done):** `100%` byte-exact rebuild verified against every regional cartridge hash.

## Port Track: `MonkeyWars`

### Dump & Asset Setup and Exact Native Port 1.0 (Complete, Archived on `release/1.0`)

- **Stage A: Recomp Port (Skipped):** Skipped intentionally because [RageWarsDecomp](https://github.com/MoAttic/RageWarsDecomp) reached `100%` byte-exact C first, allowing MonkeyWars to enter directly at Port Gate 2.
- **Stage B: Exact Native Port 1.0 (Done):** Matching C decompilation of all 5 regional cartridges running natively on Linux, Windows, and Android.
- Cross platform installers, portable archives, ROM setup wizard, and crash reporting.
- Widescreen and ultrawide support, custom resolution and render scaling, unlocked framerate, and VRR.
- Keyboard, raw mouse, 4 player gamepad support, clickable Options menus, and native Controller Pak saves.
- Quickmatch, high detail split screen weapon models, and dynamic weapon and lava lighting.

### 1.1 Active: Phases 3 to 6 Shim Removal and Engine Modernization

The 1.1 cycle retires all remaining console hardware shims, replaces legacy binary pipelines with clean native subsystems, and prepares the codebase for long term clean architecture.

#### Phase 3 Shim Removal: Graphics and Declarative UI
- Delete Fast3D, graphics display list extractors, and all legacy graphics shims in full.
- Replace guest menu clones and archive page builders with declarative host rendered 9 rect scenes across all Options, Video, Sound, Audio Output, Player, Configure, Game Bindings, Game, Cheats, Arcade, Trials, and Pause Bay screens.
- Unify widescreen backdrop, scanlines, inset framing, and tilde drop down console presentation across all aspect ratios.
- Verify clean rendering and split screen border alignment across 4:3, 16:9, 16:10, 21:9, 32:9, and portrait layouts.
- Verify 30, 60, 90, 120, unlocked, and VRR frame pacing alongside 1P to 4P split screen gameplay, weapon viewmodel UVs, particles, and HUD depth isolation.
- Maintain a 120 FPS minimum target across 1080p, 4K, and 8K (AA off) and a lean memory footprint for low end hardware.

#### Phase 4: OS, Tick, Audio, and True Multithreading
- Delete the guest audio manager (`AUDIOMGR`), RSP audio HLE, and the obsolete SDK audio build branch.
- Retire guest OS threads, scheduler queues, VI event timers, and interrupt stubs.
- Decouple four real OS thread boundaries: native audio mixing thread off VI timing, async PNG and asset streaming worker pool off the fixed guest arena, dedicated render, interpolation, and present thread over immutable command lists, and deterministic fixed tick game simulation.
- Keep thread boundaries lock free or bounded by explicit subsystem seams with deterministic unit and oracle proofs.
- Standardize user settings and control bindings on plain `config.cfg` and `autoexec.cfg` cvars while keeping JSON for structured asset packs, audio banks, and UI atlases.

#### Phase 5: Assets, Storage, and Input Off the Bus
- Decode all cartridge texture formats (CI8, CI4, IA16, RGBA16, I4) once during ROM import into plain, directly editable RGBA PNG files with JSON metadata and hash indices.
- Extract audio samples to standard WAV files, music sequences to standard MIDI files with metadata, and levels to native mesh packs.
- Delete boot time PNG to cartridge binary re-packing and delete all runtime cartridge texture decoding so the renderer uploads standard PNG and RGBA assets directly.
- Retire console controller translation for direct native input while keeping console references strictly to genuine game features (Frag Tag Bug, Censored Models, Flyover Running, Controller Pak, Rumble Pak, Expansion Pak, 3 point texture filtering, Weapon Detail, and the one time ROM importer).

#### Phase 6: Pure Native Engine (Post-1.1 and Future Milestones)
- Remove the `shim/` layer completely, retire fixed 8 MiB RDRAM and TLB arena constraints, and eliminate cosmetic renames or generic `native_` filler prefixes in favor of clean subsystem boundaries (`R_`, `S_`, `IN_`, `UI_`, `Sys_`, `Com_`, `FS_`, `Pack_`).
- Continue gradual cleanup of remaining decompilation cruft into clean, readable, unit tested C modules linked back to [RageWarsDecomp](https://github.com/MoAttic/RageWarsDecomp).
- **Real Dynamic Shadows:** Geometric shadow maps for level lights, muzzle flashes, explosions, lava, and first person weapons with Off, Low, and High tiers.
- **Enhanced Bot AI:** Mode aware team and arena behavior, weapon selection hysteresis, and melee reach tuning.
- **Layered Pack VFS and Registries:** Mod override layering for maps, textures, audio, and declarative weapon, arena, character, and mode registries.
- **Sandboxed Mod VM:** Safe runtime for custom gameplay logic, mutators, weapons, and community modes.
- **Online Multiplayer:** UDP listen and dedicated servers with input prediction, rollback netcode, state snapshots, and an in game server browser.
