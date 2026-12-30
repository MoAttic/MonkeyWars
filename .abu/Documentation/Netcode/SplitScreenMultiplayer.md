# Split screen network play

Several people on one machine join a match with people on other machines. Each machine brings its own local players over one
encrypted UDP connection and draws only its own views. The console drives all of it. There is no menu or screen for it.

The code is in [code/net](../../../code/net) and [code/game/src/NET](../../../code/game/src/NET).
[net_match.h](../../../code/net/net_match.h) holds the match, which the game, `monkeywars_server` and the tests share.

## Three limits

| Limit | What it counts | Range | Default |
|---|---|---|---|
| `max_peers` | Remote machines that may join | 1 to 15 | 7 |
| `max_players` | Fighters of the match, people and bots together | 2 to 16 | 8 |
| `local_seats` | People on one machine | 0 to 4 on a host, 1 to 4 on a joined machine | 1 |

The fighter limit is `COM_SEAT_MAX`. A larger match needs that constant raised.

## Joining

A machine claims all its seats in one handshake. Every fighter exists from the start and a bot drives it. A person who joins
takes a fighter over, and the bot takes it back when the person leaves.

A full match, another build or another `sim_hz` is refused with the reason. The host holds a refusal until it has heard the
machine, and the end of a connection is sent several times, so one lost packet hides neither.

## Simulation

The host alone steps the world, `sim_hz` times a second. It reads its own seats, collects one command for every person, steps
the world with its bots and publishes it. Snapshots go to each machine `net_rate` times a second, and the digest of every
step goes with them. A lost digest leaves one step unchecked. The command carries the view angles. What a camera looks at
does not change the step.

A joined machine shows the world of the host. With `net_predict` on, its own fighters walk ahead with their own commands and
are pulled toward the place the host reports. An error above 200 units is taken at once.

## Console commands

| Command | Effect |
|---|---|
| `net_host [port] [map] [local_seats] [max_peers] [max_players]` | Opens a match |
| `net_connect <addr[:port]> [local_seats] [passphrase]` | Joins a match by numeric address |
| `net_disconnect` | Leaves the match, or closes it on its host |
| `net_passphrase [text]` | Sets what others type to join the next match hosted here. It stays in memory |
| `net_status` | Shows the state, the links and the world digest |
| `net_players` | Lists every fighter and who drives it |
| `net_kick <slot\|peer>` | Sends a machine out of the match |
| `say <text>` | Talks to everyone |

| Setting | Default |
|---|---|
| `net_port` | 27960 |
| `net_scope` | `lan`, so a host takes machines of the local network alone |
| `net_name` | `Player` |
| `net_max_peers` | 7 |
| `net_max_players` | 8 |
| `net_rate`, snapshots a second | 30 |
| `net_predict` | 1 |

## Tests and limits

[tests/net_split_screen](../../../tests/net_split_screen) runs one process for each machine and drives them by console lines,
with a relay that can drop datagrams. Its arena is a small test world, so it needs no game packs.

- A match between real game packs at the `sim_hz` step rate has not been run.
- A host is not discovered and no router is passed. A player types a numeric address.
