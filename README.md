<p align="center">
  <a href="https://ko-fi.com/moalawi">
    <img src="https://img.shields.io/badge/Support%20me%20on%20Ko--fi-f57873?style=for-the-badge&logo=ko-fi&logoColor=white" alt="Support me on Ko-fi">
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

1. Download the [installer](https://github.com/MoAttic/MonkeyWars/releases) for Windows, Linux, or Android.
2. Run it and select your *Turok: Rage Wars* cartridge copy.
3. Launch MonkeyWars and adjust **Options** in the game.

MonkeyWars keeps your cartridge copy in the `roms` folder of your user folder and never deletes it. When an update
needs new game data, it extracts it again from that copy by itself. To read copies you keep in another folder, set
`RAGE_EXTRA_ROM_DIR` to it. MonkeyWars only reads that folder.

For project milestones, see [ROADMAP.md](ROADMAP.md). For building from source, see [docs/Building.md](docs/Building.md).

## License

[GPL-3.0-or-later](LICENSE)
