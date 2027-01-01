# Release assets and game launchers

Each GitHub release carries two kinds of download. Game launchers pick the portable kind. People who want an installer pick the standalone kind.

## Asset names

All names read `MonkeyWars-<Version>-<Platform>-<Arch>.<Extension>`.

Portable archives, for launchers and for people who unpack by hand:

- `MonkeyWars-<Version>-windows-x64.zip`
- `MonkeyWars-<Version>-windows-x86.zip`
- `MonkeyWars-<Version>-linux-x86_64.tar.gz`
- `MonkeyWars-<Version>-linux-x86_64.AppImage`
- `MonkeyWars-<Version>-linux-i386.tar.gz`
- `MonkeyWars-<Version>-android-universal.apk`

Standalone setups, the installers that carry the game and install it:

- `MonkeyWars-<Version>-windows-x86_64.exe`
- `MonkeyWars-<Version>-windows-x86.exe`
- `MonkeyWars-<Version>-linux-x86_64.run`
- `MonkeyWars-<Version>-linux-i386.run`

`SHA256SUMS` lists every file.

## The ROM folder

MonkeyWars keeps your cartridge copy in the `roms` folder of your user folder and never deletes it. When an update needs
new game data, or a game pack lost a file, it extracts it again from that copy by itself. A file there that is not a supported
ROM or a Controller Pak stays where it is and is passed over.

A ROM from any other folder can be added while the game runs, see [ADD CONTENT](Modding.md#choosing-a-mod). It is not copied to
`roms`, so keep it where the game can find it again or put it there. What was installed is recorded in `config/installs/`.

## When a pack lost a file

Every start checks that each installed pack still holds its files. With all of them there the game starts without any ROM.
Files of your own in `overrides/ragewars/` and in mods are never a fault, and stand in for a file that a pack lost.

- **Rage Wars** is required. Its files are recorded in `config/packs/ragewars/` when they are extracted. When one is gone and
  its ROM is not there, the start names it and any button exits. To give up an edition for good, delete its `.pk3` in
  `games/ragewars/` and its `.files` in `config/packs/ragewars/`.
- **Turok 1 to 3 and GTA San Andreas** are optional. When one of them is broken and its image is not there, the start names it
  and any button continues without what it lacks.

The same folder takes the cartridge and disc images of other games whose characters
[MoAExampleMods](https://github.com/MoAttic/MoAExampleMods) makes into a pack. At startup MonkeyWars installs each one that
is missing or out of date to `packs/<id>/<id>.rompack`, on the same screen as its own ROM, and leaves the image where it is.

| Pack | Releases it is made from |
|---|---|
| `turok1` | Turok: Dinosaur Hunter of the USA, Europe and Germany, every revision |
| `turok2` | Turok 2: Seeds of Evil of the USA, Europe and Germany, every revision |
| `turok3` | Turok 3: Shadow of Oblivion of the USA and Europe |
| `gtasa` | Grand Theft Auto: San Andreas of the USA, v1.03 and v3.00 |

One image of a game is enough, and a second region or revision of it adds nothing. A cartridge may be a `.z64`, `.v64` or `.n64`, a
disc a `.iso`, `.chd`, `.bin` or `.cue`, and either may lie in a `.zip`. Demos and betas are refused with the reason.

To use copies you keep in another folder, set `RAGE_EXTRA_ROM_DIR` to it. MonkeyWars looks there at startup, after the
`roms` folder. It only reads that folder and never writes, moves or deletes anything in it. It ignores Controller Paks
there.

## Why the names never collide

- The 64 bit Windows zip says `x64` and its setup says `x86_64`. The 32 bit pair says `x86` and differs in extension.
- The Linux downloads of one architecture differ in their extension only.
- No portable name ends in `.exe` or `.run`, and no setup name ends in `.zip`, `.tar.gz`, `.AppImage` or `.apk`.
- Only the Android APK serves Android, so no setup competes with it.

## Globs for a launcher listing

Use these as the asset patterns. Each selects exactly one file of a release.

- Windows: `MonkeyWars-*-windows-x64.zip`
- Linux: `MonkeyWars-*-linux-x86_64.tar.gz`
- Android: `MonkeyWars-*-android-universal.apk`

A launcher that needs the installer would use these:

- Windows setup: `MonkeyWars-*-windows-x86_64.exe`
- Linux setup: `MonkeyWars-*-linux-x86_64.run`

Every portable zip and tarball holds `recomplauncher.json` at their top. The game starts as `monkeywars.exe` or `monkeywars`, never as a setup.

## What the checks pin

- `release_names check-set` (tools/ci/release_names.c) accepts the portable archives together with the standalone setups, one file per slot. A second file in a slot is refused. An AppImage without its tarball is refused, and so is a set that lacks Linux, Windows or Android.
- The release job stops when any file listed above is missing or empty.

## Releases

The release job on GitHub builds both kinds, scans every file with YARA-X, attests its build provenance and publishes them in one step.
