# Content and netplay contract

This page fixes what lies where in the user folder, which numbers name a build, and how two players find out whether they
can share a match. The console commands `net_host` and
`net_connect` and the `monkeywars_server` program use it. The network beta comes after 1.1. A server join and a recorded match use the same check.

## The user folder

Every platform uses the same folders.

| Folder | Content |
|---|---|
| `games/ragewars/` | the game packs made from your ROM |
| `roms/` | the inbox for ROMs of the game and of example mods. They are only read, and a refused file stays |
| `config/packs/ragewars/<edition>.files` | the files that the pack of an edition held when it was extracted |
| `mods/<id>/` | mods that replace files. `fs_game` names the active one |
| `packs/<id>/<id>.rompack` or `.modpak` | additive packs, mounted at start and when a pack or mod is turned on or off. One that is turned off is in no header |
| `overrides/ragewars/` | loose files of your own over the game packs |
| `downloads/` | reserved for modpaks that a server sends. Nothing in it is mounted by itself |
| `saves/*.mpk` | the Controller Paks, which hold the progress of *Turok: Rage Wars* alone |
| `saves/<pak>.<identity>.save.json` | the progress of a player in every other game, mod, pack and mode |
| `config/`, `cache/`, `logs/`, `crashes/` | settings, caches and reports |

[Games on MonkeyWars](Games.md) says which progress goes where.

`packs/` is the only folder that is read for additive packs. An additive pack in `mods/` is refused with a line on stderr.

## The numbers of a build

| Name | Example | Meaning |
|---|---|---|
| `engine_version` | `1.1.0` | the version for the player. It is shown and never decides |
| `net_protocol` | `1` | the network messages and the content header. Any change of either raises it by one |
| `sim_abi` | 64 hex digits | the SHA-256 of the sources that decide a match |

`code/qcommon/com_identity.h` declares them and `cmake/identity.cmake` lists the sources behind `sim_abi`. Builds of the same
sources have the same `sim_abi` on every platform. Any edit of those sources changes it, also one that changes no rule.
It says that two builds run the same code. It does not prove that they compute the same bits, so a match still compares its
state while it runs.

## The two digests of a pack

Each mounted pack has two SHA-256 digests.

- **Gameplay** covers levels, collision, navigation, hit boxes, models, weapons and rules. It must always match.
- **Cosmetic** covers textures, images, fonts, sounds, music, interface data and the light and sky of a level, with the
  extraction record of a pack, which names each of them. It must match only on a strict server.

`Pack_PathCosmetic` in `code/assets/pack_manifest.c` lists the cosmetic files. Every other file counts as gameplay, so a new
kind of file is checked until someone lists it there. Models count as gameplay because a changed model can show a player
through a wall.

A digest is the SHA-256 over the files of its part in the order of their paths. Each file adds its path, a NUL byte and the
64 hex digits of its own SHA-256. The editions in `games/ragewars/` count as one pack, and so do the archives and the loose
files of a mod. Where two of their layers hold the same path, only the file that wins counts.

Pictures and sounds of your own in `overrides/` are fine on a normal server. A level, model or rules file there is a mismatch.

## The content header

`code/qcommon/com_content.h` holds the struct, its text and the comparison. The text is JSON:

```json
{
  "schema": "monkeywars.content/1",
  "engine_version": "1.1.0",
  "net_protocol": 1,
  "sim_abi": "<64 hex digits>",
  "fs_game": "",
  "strict": false,
  "packs": [
    {
      "kind": "game",
      "id": "ragewars",
      "title": "ragewars",
      "gameplay_sha256": "<64 hex digits>",
      "cosmetic_sha256": "<64 hex digits>"
    }
  ]
}
```

`kind` is `game`, `rompack`, `modpak`, `overrides` or `mod`. A header names one game, at most one mod and one `overrides`, and
each additive pack once. The mod is the one in `fs_game`. A text with a missing, unknown or malformed member, or with another
schema, is refused as a whole.

`Pack_ContentManifest` builds the header of what is mounted. It reads every file, so it runs for a join, a recording or a
diagnosis and never in a frame. The server names only the packs that the match uses, and `strict` is its choice.

## The answers

`Com_ContentCompare` takes the header of the match and the one of the player. It gives the first cause in this order, with
a message that says what to do.

| Answer | Cause |
|---|---|
| `PROTOCOL_MISMATCH` | another `net_protocol` or `sim_abi` |
| `MISSING_ROMPACK` | the match needs a rompack that the player lacks |
| `MISSING_MODPAK` | the match needs a modpak that the player lacks |
| `CONTENT_MISMATCH` | another active mod, or a pack or override that differs |

Packs that only the player has are no cause. An arena or character is always named `<pack>:<entry>`, never by its number,
because the numbers depend on the packs that are mounted.

## Downloads

Only a modpak may travel. A rompack is made from a cartridge or disc of the player, so no server may send one and no
client may take one. The player is told to put an own ROM or disc image of that game in `roms/`.
`Com_ContentMayTransfer` is this rule.

A downloaded modpak goes to `downloads/` and only after the player agrees. It is mounted for the match that asked for it and
never by itself. A download never writes to `games/`, `packs/` or `mods/`.

## Looking at it

The console command `content` prints the versions of the build and the first 16 digits of both digests of every mounted pack.
Two players who compare these lines see at once which pack differs.

## The world snapshot

A frame of a match runs in three calls: `Scene_StepWorld`, `Scene_DrawWorld` and `Scene_FinishWorld`. The draw changes
nothing that a step reads, so a host without a view steps the same world:

- The step builds every pose with its attachment effects, glints and hit twists. The draw finds each pose made. On a paused
  frame it builds one for the picture alone, which draws no number and spawns nothing.
- `g_stepVolumeBounds` decides which actors, particles and effects step. It surrounds the fighters and no camera moves it.
- The random shakes of a camera draw from the camera's own generator. `Scene_DrawTookSharedRandom` tells whether a draw moved
  the Shared record. It never may.

The view angles of a player also reach the step in the move command. A mouse sends the angles it wants with the look bit. Any
other device sends its stick, and the step eases the view after it.

The tick state of the game is one part named `random`, the Shared random record. The world is not a part, because it
cannot restore itself.

`World_ReplicationOps` names the entities of a match. Ids 0 to 63 are fighters by seat, ids 64 to 191 the particle slots
that hold an effect that can hurt a fighter, and ids 192 and up the platforms and lifts. Each record is made of 4 byte
fields. A reused id gets a new generation. Fighters have priority 255 and other entities less the farther they are from the
viewer. The world log is empty. `World_SnapshotDigest` hashes every record in id order.

A fighter record also holds the held buttons and the score, from which a joined machine plays the weapon and the score list.

## A network match

`code/net` runs a match and `docs` calls it a net match. The console opens and joins it, there is no menu:

| Command | Effect |
|---|---|
| `net_host [port] [map] [local_seats] [max_peers] [max_players]` | opens a match on the arena and the settings of the match commands |
| `net_connect <addr[:port]> [local_seats] [passphrase]` | joins the match at a numeric address |
| `net_disconnect` | leaves it, or closes it on its host |
| `net_passphrase [text]` | what others type to join the next match hosted here. It stays in memory |
| `net_status`, `net_players` | the links, the digest and the views, and who drives each fighter |
| `net_kick <slot or peer>` | sends a machine away, by one of its players or as `peer2` |
| `say <text>` | talks to everyone |

Three limits stay apart. `net_max_peers` counts the machines that may join (1 to 15). `net_max_players` counts the fighters, people
and bots (2 to 64, the participants MoTech tells apart and the length of every table of the game). `local_seats` counts the people on one machine (up to 4, its pads).
A machine claims all its seats in one handshake and sends their commands in one packet a step over one encrypted UDP connection.
It draws a view for its own seats alone.

Every fighter exists from the start. A person who joins takes one over from a bot, and a bot takes it back when the person
leaves. The host refuses a machine too many, or more seats than bots, because the match is full.

The host steps the world once an engine tick, `sim_hz` times a second, and refuses a machine with another `sim_hz`. It sends
each machine up to `net_rate` snapshots a second with the digest of each step. `net_status` on a joined machine tells how many of the received steps have the digest of the host.
A snapshot fits one datagram, so in a step with dozens of projectiles the far ones arrive a snapshot or more later, and that step does
not have the digest of the host. The joined machine plays
the arena as a shadow (`PORT/NET_SEAM.H`): its own code draws and sounds the match, and the host alone decides places, health,
actions, weapons and scores. Its own fighters walk ahead of the host and are pulled to the place the host gives them.
`net_predict 0` turns that off.

The match digest of the handshake covers `net_protocol` and `sim_abi`. The content header of the host follows, and
`Com_ContentCompare` names what differs. A message of `code/net` that changes raises `net_protocol` by one.

A network match starts without the start notice and skips every camera track, on the host and on a machine that joins late. A dead
person of another machine returns after 76 authored frames, thirty a second, or on a press once 20 have passed. `monkeywars_server` hosts a match with
`net_host [port] [map] 0` from its standard input and draws nothing. It leaves the results of a match by itself, so the next
`net_host` starts from its main menu. A machine that leaves while the arena loads sees the match end as it opens. A match opens
from the main menu alone, and a machine on another page is told to go back to it.

Pickups are not in a snapshot yet. A joined machine takes them away by its own game code.
