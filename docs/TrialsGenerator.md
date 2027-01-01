# The generator of The Netherscape

The Netherscape is a climb without end. `code/trials/trials_endless.c` makes its pages from a seed, and
`code/trials/tests/endless_vectors.json` holds nine of them for the test. A change of any draw of a page raises
`TRIALS_GENERATOR`, and a saved climb of another version ends. `trials_test_endless write` prints a new document.

A page is a unit of the generator and of the save alone. The map joins the pages to one strip that scrolls.

## Streams

Every question has a random stream of its own, so the answer to one never moves another. A stream is
`motech_rng_seed(seed, motech_rng_key(label) + number)`. `range(a, b)` is `motech_rng_range_u32` with `b` left out, and
`odds(n, d)` is `range(0, d) < n`. A pool gives a number away once and keeps the order of the others.

| Label | Number | Question |
|---|---|---|
| `monkeywars.trials.section.1` | page | rooms and links |
| `monkeywars.trials.theme.1` | page times 2, plus the block | the pack of three floors |
| `monkeywars.trials.room.1` | room times 256, plus its rerolls | what a room holds |
| `monkeywars.trials.deck.1` | page times 256, plus the mode | the order of the cartridge arenas |
| `monkeywars.trials.packdeck.1` | page times 256, plus the block | the order of the pack arenas |
| `monkeywars.trials.boss.1` | how often the deck was used up | the order of the bosses at the gates |
| `monkeywars.trials.warden.1` | page | the order of the story bosses between doors and gates |
| `monkeywars.trials.mini.1` | page | the order of the mini-bosses |
| `monkeywars.trials.start.1` | seat | the weapon a fighter starts the climb with |
| `monkeywars.trials.start.item.1` | none | the item the bag of a climb starts with |
| `monkeywars.trials.offer.1` | room times 256, plus its rerolls | the weapon or the lifeline of a won room |
| `monkeywars.trials.ammunition.1` | room times 256, plus its rerolls | the ammunition of a won room |
| `monkeywars.trials.drop.1` | drops of the match so far, on the seed of the match | whether a drop is an item to carry, and which |
| `monkeywars.trials.ally.1` | none, on the seed of the match | the fighter of an ally |
| `monkeywars.trials.match.1` | matches started | the seed of a match |

## The start

A fighter starts a climb with its melee weapon and one of the 15 other weapons, `range(0, 15)`, in place of the ranged one of its
own. The second fighter draws from the 14 that are left. Both weapons join the arsenal, so either fighter may carry them. A fighter
with fixed weapons keeps those. A save holds the weapons themselves, so this draw does not raise `TRIALS_GENERATOR`. The maps of
packs draw nothing.

The bag of a climb starts with one item, any kind with the same odds. It is one for the run, not one for each fighter. A save
holds the bag itself, so this draw does not raise `TRIALS_GENERATOR` either.

## The items to carry

The bag has four places, which the players of a climb share. An item of any kind takes one, and two of them at most are lifelines.
`code/game/include/TRIALS/TRIALS_ITEMS.H` is the one list of the seven kinds: ally, supply, reroll, bullets, energy, explosives and
ultra health.

In a match of a climb one of four drops of ammunition and health is an item to carry (`odds(1, 4)`), of any kind the bag has a place
for, each with the same odds. With a full bag every drop is a plain one. A gold light marks the item. A player of the run who walks
over it adds it to the bag, the bot of Player 2 included. Opponents and the ally leave it. What a match finds stays after a loss,
while a crash loses it with the match.

An item is used on the page of the items over the map and works in the next match. Until that match starts it can be taken back. What
a match uses leaves its place as the match starts. A won room fills the bag with its reward first and its ammunition after that, and
what finds no place is lost.

The Trials of the cartridge and the maps of packs have no such drops and no start item.

## The arms of a match

A match arms its players from the run alone. Each one starts with the first weapon of its rack in hand, in the order of the columns
of the chooser, and with one pickup of the ammunition it draws on. The map and the notice before the match show that same rack.

## Rooms and links

A page has six floors of seven columns. The gates stand on the sixth floor.

1. The climb starts at one node on the first floor, in one of the three middle columns. It is open from the start and is a match
   as any other. `range(1, 4)` branches stand on the second floor, at most two columns aside, and the start node leads to each
   of them. No other room stands on these two floors. Every page after the first has three to five doors on its first floor
   instead, in any columns.
2. One gate stands in any column but the two outer ones. After the first page there are two of them with `odds(1, 3)`, one in
   the three columns on the left and one in the three on the right.
3. The branches, or the doors, are shuffled and each sends a route up. A route takes one of the ways below by weight. A way counts only when its
   line is free: no link crosses another one, runs through a room or doubles one. A route that meets another one joins it. Any
   route but the first may end in a challenge on any floor over its first room (`odds(1, 5)`). The fifth floor leads to the nearest gate.
4. A gate that no route reached is linked to the nearest room of the fifth floor with a free line. Without one it goes away.
5. `range(2, 5)` rooms hang beside plain rooms: a bonus (`odds(3, 5)`) or else a challenge. `range(1, 4)` more links join rooms
   that are there, so the web has rings.
6. Bosses take the place of plain rooms and challenges between the doors and the gates: a mini-boss on the first page, then
   `range(1, 4)` bosses, each of a story with `odds(1, 3)` and else a mini-boss. No two bosses stand side by side.

| Way | Weight |
|---|---|
| one floor up, one column aside | 5 each |
| one floor up | 2 |
| one floor up, two columns aside | 2 each |
| two floors up | 1 |
| two floors up, one column aside | 1 each |
| one column aside, never twice in a row and never as the first step of a route | 2 each |

When the web leaves a route no way, the page is drawn again with the next numbers of its stream. Each door of the next page
belongs to the nearest gate. The rooms and links depend on the seed alone, so a saved climb goes on when a pack is installed
or removed.

## Themes and bosses

Floors 1 to 3 and floors 4 to 6 of a page each take one theme: `range(0, packs + 1)`, where 0 is the cartridge and `packs` counts
the packs with an arena that no story boss owns. `TrialsRoom.theme` holds the id of the pack, and `TrialsFlow_Theme` gives the one of the
room in play. A plain room of a pack theme plays Bloodlust in an arena of that pack. Its bots
come from the fighters of the pack when it has enough for the room, else from those and the fighters of the cartridge.

Story bosses are those of the cartridge, and they do not follow the theme:

- A gate takes the next boss of one shuffled deck of all story bosses. Two gates of a page never have the same one.
- A story boss between doors and gates is none of those at the gates of its page.
- A mini-boss comes with `odds(1, 2)` from the cartridge and else from the packs. It is a champion, which is a fighter with twice
  the health of its character. A champion fights in an arena of the theme.

## Numbers

| Room | Bots | Goal | Minutes | Reward |
|---|---|---|---|---|
| Match | 2, 3 on page 2, 4 after | 6, up to 14 | 5 | weapon |
| Bonus | 2 | 6, up to 14 | 5 | lifeline 12 of 20, else weapon |
| Challenge | 3, up to 6 | 10, up to 18 | 5 | lifeline 10, weapon 6, life 4 of 20 |
| Mini-boss | a champion 1, up to 3, one of a pack none, up to 2 | the boss | 10 | as a challenge |
| Story boss | none, 1 or 2 from page 5 | the boss | 10 | life at a gate, else a lifeline |

Frag Tag asks for 3 tags, up to 6. The bots are easy on page 1, medium on pages 2 and 3 and hard after that, and one step harder
in a challenge. A mini-boss is one step harder than its bots. A boss match is lost with the third fall.

## The fog

`TrialsRun_Sight` holds the one rule of the fog. A room that is open or cleared shows whole. The two floors over the highest open
room show dim, so forks and bosses are seen ahead. Everything over them is hidden. A page turn closes the rooms left behind, so one that
was not won is lost and the map draws every link to it broken.
