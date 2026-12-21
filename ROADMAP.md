# Roadmap

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/roadmap-dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="docs/assets/roadmap-light.svg">
    <img src="docs/assets/roadmap-light.svg" alt="MonkeyWars Roadmap">
  </picture>
</p>

## 1.0 Released (Archived on `release/1.0`)

- Matching C decompilation of all 5 regional cartridges running natively on Linux, Windows, and Android.
- Cross platform installers, portable archives, ROM setup wizard, and crash reporting.
- Widescreen and ultrawide support, custom resolution and render scaling, unlocked framerate, and VRR.
- Keyboard, raw mouse, 4 player gamepad support, clickable Options menus, and native Controller Pak saves.
- Quickmatch, high detail split screen weapon models, and dynamic weapon and lava lighting.

## 1.1 Active: Zero Shim Engine Cleanup and Modernization

The 1.1 cycle retires all remaining console hardware shims, replaces legacy binary pipelines with clean native subsystems, and prepares the codebase for long term clean architecture.

### 1. Full Shim Removal and Clean Subsystem Boundaries
- Delete Fast3D, graphics display list extractors, and all legacy graphics shims in full.
- Delete the guest audio manager (`AUDIOMGR`), RSP audio HLE, and the obsolete SDK audio build branch.
- Retire guest OS threads, scheduler queues, VI event timers, interrupt stubs, and fixed 8 MiB RDRAM and TLB arena constraints.
- Remove the `shim/` layer completely and eliminate cosmetic renames or generic `native_` filler prefixes in favor of clean subsystem boundaries (`R_`, `S_`, `IN_`, `UI_`, `Sys_`, `Com_`, `FS_`, `Pack_`).
- Keep console references strictly to genuine game features (Frag Tag Bug, Censored Models, Flyover Running, Controller Pak, Rumble Pak, Expansion Pak, 3 point texture filtering, Weapon Detail, and the one time ROM importer).

### 2. One Time ROM Importer and Direct Standardized Asset Packs
- Decode all cartridge texture formats (CI8, CI4, IA16, RGBA16, I4) once during ROM import into plain, directly editable RGBA PNG files with JSON metadata and hash indices.
- Extract audio samples to standard WAV files, music sequences to standard MIDI files with metadata, and levels to native mesh packs.
- Delete boot time PNG to cartridge binary re-packing and delete all runtime cartridge texture decoding so the renderer uploads standard PNG and RGBA assets directly.

### 3. Declarative 9 Rect Menu UI and Cvar Config
- Replace guest menu clones and archive page builders with declarative host rendered 9 rect scenes across all Options, Video, Sound, Audio Output, Player, Configure, Game Bindings, Game, Cheats, Arcade, Trials, and Pause Bay screens.
- Unify widescreen backdrop, scanlines, inset framing, and tilde drop down console presentation across all aspect ratios.
- Standardize user settings and control bindings on plain `config.cfg` and `autoexec.cfg` cvars while keeping JSON for structured asset packs, audio banks, and UI atlases.

### 4. True Multithreading Clean Code
- Decouple four real OS thread boundaries: native audio mixing thread off VI timing, async PNG and asset streaming worker pool off the fixed guest arena, dedicated render, interpolation, and present thread over immutable command lists, and deterministic fixed tick game simulation.
- Keep thread boundaries lock free or bounded by explicit subsystem seams with deterministic unit and oracle proofs.

### 5. Rendering, Aspect Ratio, and Framerate Verification
- Verify clean rendering and split screen border alignment across 4:3, 16:9, 16:10, 21:9, 32:9, and portrait layouts.
- Verify 30, 60, 90, 120, unlocked, and VRR frame pacing alongside 1P to 4P split screen gameplay, weapon viewmodel UVs, particles, and HUD depth isolation.
- Maintain a 120 FPS minimum target across 1080p, 4K, and 8K (AA off) and a lean memory footprint for low end hardware.

### 6. Gradual Decompilation Cleanup
- Piecemeal refactoring of remaining decompilation cruft into clean, readable, unit tested C modules while preserving clear documentation links back to [RageWarsDecomp](https://github.com/MoAttic/RageWarsDecomp).

## Post 1.1 and Future Milestones

- **Real Dynamic Shadows:** Geometric shadow maps for level lights, muzzle flashes, explosions, lava, and first person weapons with Off, Low, and High tiers.
- **Enhanced Bot AI:** Mode aware team and arena behavior, weapon selection hysteresis, and melee reach tuning.
- **Layered Pack VFS and Registries:** Mod override layering for maps, textures, audio, and declarative weapon, arena, character, and mode registries.
- **Sandboxed Mod VM:** Safe runtime for custom gameplay logic, mutators, weapons, and community modes.
- **Online Multiplayer:** UDP listen and dedicated servers with input prediction, rollback netcode, state snapshots, and an in game server browser.
