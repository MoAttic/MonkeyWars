<p align="center">
  <a href="https://itsmo.me/support">
    <picture>
      <source media="(prefers-color-scheme: dark)" srcset="docs/assets/readme-support-colophon-dark.svg">
      <source media="(prefers-color-scheme: light)" srcset="docs/assets/readme-support-colophon-light.svg">
      <img src="docs/assets/readme-support-colophon-light.svg" alt="support this project, itsmo.me/support" width="340">
    </picture>
  </a>
</p>

<p align="center">
  <img src="docs/assets/monkeywars-logo.png" alt="MonkeyWars" width="420"><br>
  <sup>Free font by <a href="https://www.pixelsagas.com/">Pixel Sagas</a></sup>
</p>

MonkeyWars is a game preservation and modernization project for *Turok: Rage Wars* (Nintendo 64), restored from the [*Turok: Rage Wars* decompilation effort](https://github.com/MoAttic/RageWarsDecomp).

> No game content is included. Supply your own legally acquired *Turok: Rage Wars* cartridge copy.

## Features

Runs natively on **Linux**, **Windows**, and **Android**.

**Modernization**
* Widescreen and ultrawide support
* Custom resolution and render scaling
* Unlocked framerate and VRR support
* Anti aliasing
* Texture filtering
* Keyboard and raw mouse support
* Clickable menus
* Full control rebinding
* Native Controller Pak saves
* Multi ROM support
* Experimental mod support ([docs/Modding.md](docs/Modding.md))

**Gameplay Enhancements**
* Quickmatch
* Enhanced menus
* Optional dynamic weapon lighting
* High detail weapon models in split screen

## Install

Get the file for your platform from the [releases page](https://github.com/MoAttic/MonkeyWars/releases).

**Windows and Linux**

1. Run the installer: the `.exe` on Windows or the `.run` on Linux.
2. Select your *Turok: Rage Wars* cartridge copy when it asks.
3. Launch MonkeyWars and adjust **Options** in the game.

**Android**

1. Install the single universal `.apk`.
2. On first start, pick your *Turok: Rage Wars* ROM or ZIP archive in the file picker.
3. When it has been checked and unpacked, adjust **Options** in the game.

See [the ROM folder](docs/Launchers.md#the-rom-folder) for where your copy is kept.

For project milestones, see [ROADMAP.md](ROADMAP.md). For building from source, see [docs/Building.md](docs/Building.md). For the fuzz programs, see [docs/Fuzzing.md](docs/Fuzzing.md).

## License

[GPL-3.0-or-later](LICENSE)
