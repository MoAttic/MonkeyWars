# Linux packages

MonkeyWars Setup (`MonkeyWars-<version>-linux-x86_64.run`) is Shimmy's installer: it asks for the player's
cartridge images and installs the game per user with its menu entry.

The deb uses `/usr/games/monkeywars` and keeps user data in
`$XDG_DATA_HOME/monkeywars` (default `$HOME/.local/share/monkeywars`). Packages include
no ROM. Start it once with `monkeywars --rom /path/to/rom.z64` to validate the player's dump and prepare the base
data.

The deb supplies `/usr/lib/games/monkeywars/default.cfg`.
The game reads it before the user's `config.cfg` and `autoexec.cfg`.
The package does not write a user config.
`in_controlScheme` accepts 0 for Normal, 1 for Arcade and 2 for PC.
A change applies to all four players.

## Dedicated server

Every Linux package carries `monkeywars_server` beside the game, and the deb also links it as
`/usr/games/monkeywars_server`. It needs only the C library, its math library and the loader. Run it as
`monkeywars_server --user-dir PATH`, with a user folder whose game pack the game has installed.
The Windows packages have no server.
