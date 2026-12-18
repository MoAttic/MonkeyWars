# Release assets and game launchers

Each GitHub release carries two kinds of download. Game launchers pick the portable kind. People who want an installer pick the standalone kind.

## Asset names

All names read `MonkeyWars-<Version>-<Platform>-<Arch>.<Extension>`.

Portable archives, for launchers and for people who unpack by hand:

- `MonkeyWars-<Version>-windows-x64.zip`
- `MonkeyWars-<Version>-linux-x86_64.tar.gz`
- `MonkeyWars-<Version>-linux-x86_64.AppImage`
- `MonkeyWars-<Version>-android-universal.apk`

Standalone setups, the installers that carry the game and install it:

- `MonkeyWars-<Version>-windows-x86_64.exe`
- `MonkeyWars-<Version>-linux-x86_64.run`

`SHA256SUMS` lists every file.

## Why the names never collide

- The Windows zip says `x64` and the Windows setup says `x86_64`.
- The Linux tarball, the AppImage and the Linux setup share `x86_64` and differ in their extension only.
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

Both archives hold `recomplauncher.json` at their top. The game starts as `monkeywars.exe` or `monkeywars`, never as a setup.

## What the checks pin

- `tools/ci/release_names.sh check-set` accepts the portable archives together with the standalone setups, one file per slot. A second file in a slot is refused. An AppImage without its tarball is refused.
- `tools/ci/test_release_workflow.sh` lists all six assets for one version and matches every glob above against all of them. It also matches a set of version strings, including `nightly` ones, to show that no setup matches a portable glob and no portable archive matches a setup glob.
- `tools/ci/test_publish.sh` pins the accepted and refused sets.

## Releases

The release job on GitHub builds both kinds, scans every file with ClamAV and attaches them in one step.
