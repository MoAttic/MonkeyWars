# Control bindings

- `bind <key> "<statement>; <statement>"` binds a keyboard key, `mouse1` to
  `mouse8` or a pad button, `pad0` to `pad25`. A `+` statement holds a game or
  menu target. Any other statement is a console command, which runs once when
  the key goes down. A pad button runs it for the pad of every player.
- `bind pad4 "view_next"` follows the next bot from the Back button.
  `bind f3 "toggle r_showFps"` flips a cvar. `bind f4 "r_fog 2"` sets one.
- `view_next` and `view_prev` move the camera of a bot match to the next or the
  previous bot. `view_slot <1-8>` moves it to the bot of one player slot. A bot
  another camera follows is no choice. `g_viewCycle N` does `view_next` every N
  seconds.
- `viewports N` shows N split screen cameras in the match in play, from one per
  person (at least 1) to one per fighter. Bots gain cameras in the order they
  join. A network match keeps its views.
- Key Bindings lists the two view commands on its Console tab. The `bind`
  command takes every other command, such as `bind l "dynamic_light"`.
- A key does one thing in the game: a new game target or command from Key
  Bindings takes the place of the old one. The menu target of the key stays.
- The factory binds go in first and `config.cfg` runs over them, so a saved
  bind and a saved unbind both hold on the next start.
