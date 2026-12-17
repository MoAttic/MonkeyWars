# Linux packages

MonkeyWars Setup (`MonkeyWars-<version>-linux-x86_64.run`) is Shimmy's installer: it asks for the player's
cartridge images and installs the game per user with its menu entry.

The deb uses `/usr/games/monkeywars` and keeps user data in
`$XDG_DATA_HOME/monkeywars` (default `$HOME/.local/share/monkeywars`). Packages include
no ROM. Start it once with `monkeywars --rom /path/to/rom.z64` to validate the player's dump and prepare the base
data.

The deb supplies `/usr/lib/games/monkeywars/default.cfg`.
The game reads it before the user's `monkeywars.cfg` and `autoexec.cfg`.
The package does not write a user config.
`in_controlScheme` accepts 0 for Normal, 1 for Arcade and 2 for PC.
A change applies to all four players.
