# MonkeyWars spec

This wiki is the spec level record of how MonkeyWars treats the quirks of
*Turok: Rage Wars* (Nintendo 64). It is mirrored from the `wiki/` folder of the
repository, so every change is reviewed in a commit first.

Every claim describes the source tree it ships with. Paths are relative to the
repository root.

## Pages

- [Engine Quirks Erased](Engine-Quirks-Erased): console limits the port removes.
- [Gameplay Quirks Preserved](Gameplay-Quirks-Preserved): feel the port keeps.
- [Movement and Feel Spec](Movement-and-Feel-Spec): the numbers behind the feel.
- [Quake3 Clean Code Audit](Quake3-Clean-Code-Audit): the audit method and log.
- [Source Console and Loader](Source-Console-and-Loader): console and loader.
- [Control Bindings](Control-Bindings): keys and pad buttons on console commands.
- [Extensions](Extensions): post parity 1 to 1 human and AI actors and solo 2P Team Trials.

## The boundary

- Erased: anything that exists only because of 1999 hardware, the Fast3D 4:3
  assumption, or a driver bug. The player never sees the quirk, only its absence.
- Preserved: anything the player feels. Movement, aim, tick rate, filtering,
  weapons, arena and Trials structure and font stay as shipped.
- Test of the boundary: if removing it changes a replay of the cartridge, it is
  preserved. If it only changes frame time, memory or a crash, it is erased.

## Rules of the record

- Every quirk names a file and a symbol.
- A quirk with no verified path is not listed.
- Status is one of `erased`, `preserved` or `open`. `open` means the quirk is
  still present in the source and tracked.

## Sources

- Port notes inside the repository: `docs/EngineQuirks.md`.
- Build and runner: `docs/Building.md`, `docs/Runner.md`.
- Decompilation base: the RageWarsDecomp project linked from `README.md`.
