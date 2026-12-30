<p align="center">
  <a href="https://ko-fi.com/moalawi">
    <img src="https://img.shields.io/badge/Support%20me%20on%20Ko--fi-f57873?style=for-the-badge&logo=ko-fi&logoColor=white" alt="Support me on Ko-fi">
  </a>
</p>

<p align="center">
  <img src="docs/assets/monkeywars-logo.png" alt="MonkeyWars" width="420"><br>
  <sup>Free font by <a href="https://www.pixelsagas.com/">Pixel Sagas</a></sup>
</p>

MonkeyWars is an engine and port that runs *Turok: Rage Wars* (Nintendo 64), restored from the [*Turok: Rage Wars* decompilation effort](https://github.com/MoAttic/RageWarsDecomp). *Turok: Rage Wars* is one game on it, beside *Turok 1*, *Turok 2* and *Turok 3*, whose arenas and fighters come as packs. See [Games on MonkeyWars](docs/Games.md).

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
* Native Controller Pak saves for *Turok: Rage Wars*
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
