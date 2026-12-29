# Pack bosses

A boss of an [additive pack](Modding.md#additive-packs) is one file, `data/<pack>/bosses/<id>.json`
(`monkeywars.boss/1`), and is named `<pack>:<id>`. No list names it: the file alone makes the boss. It needs a body, which is
a [character](PackCharacters.md) of a pack, and an arena of a pack. A file that breaks a rule is left out with its reason in
the log, and the rest of its pack still loads. The schema is `code/assets/schemas/monkeywars.boss.1.schema.json`, and three
whole bosses stand in `code/trials/tests/fixtures/data/fixture/bosses`.

A character with `"boss": true` in `pack.json` is a body for bosses alone. No menu offers it and no draw picks it.

Try a boss from the console: `boss fixture:warden`, `boss fixture:warden 3 bot` with a bot beside you, or
`boss fixture:warden 3 human:2` for two people. Three falls of the players lose it.

## Rank

`rank` is `story` or `mini`. A story boss owns its arena: no room without a boss plays there. A mini-boss shares its arena with
the other rooms, so it can stand in any arena of any pack, and it may go without `intro`. The match then opens as every match in
that arena does, and the boss waits at its `start`. Both fight by the same rules, and one match has one boss of either rank.

## Places

Places of the arena are metres of the arena. A yaw of 0 looks along -z and one of 90 along -x. Places on the body are metres
of the body from its feet: +x is its left, +y up and +z its front, as in its model. `hull` is the box that shots meet, so a
large boss needs a large one. `health` is in points, and a fighter of Rage Wars has 100.

## Intro

`intro.tour` is a `motech.camera-tour/1` document, the same as `camera-tour.json` of an arena, that does not loop. It flies
in place of the tour of the arena. The original game stood its own hero in such a pan. This file has only the place of that
hero, `intro.hero`: the fighter that player 1 chose stands there, and a file that names a model for it is refused.
`intro.boss` is the place of the boss. The match starts after the pan, or on the confirm that ends it.

## Phases

The phases run in order. Each but the last says in `until` what ends it: `health`, the share of its health the boss is down
to, or `broken`, the weak points that have to be broken. `body` is the share of a hit on the body that counts, from 0 to 1.
Only the weak points a phase lists are open, and only its attacks are used. A phase that could never end is refused.

| `move` | The boss |
|---|---|
| `hunt` | runs, jumps and shoots as a bot of Rage Wars does |
| `hold` | stands still and turns to the nearest player |
| `path` | goes from mark to mark at its `speed`, through the air when the marks are up there |
| `teleport` | stands on another mark `every` so many seconds |
| `leap` | leaps `every` so many seconds to where the nearest player stood, and hurts all around its landing |

## Weak points

A shot meets the weak point on its line, but no deeper than the middle of the hull, so one at the back is safe from the
front. A hit there counts `scale` times. `breaks` gives it `health` of its own. Once that is gone the boss is stunned for
`stun` seconds: it stands still, holds its fire and takes every hit whole. A weak point that `mends` is whole again after the
stun, which makes a cycle. One that does not is gone for good, as a rotor or an armor plate.

## Attacks

An attack warns for `warn` seconds, strikes `count` times with `gap` seconds between, and rests for `rest`. A `shot` fires a
weapon of Rage Wars, whose damage it does, at the nearest player. It fires no weapon of a pack. `spread` fans its strikes out from side to side: at once
with a `gap` of 0, else as a sweep. A `burst` hurts everyone within `radius`, less the farther out, around the boss or `at`
the `target`. The difficulty of the match scales both. `cue` plays a sound of the character as the warning.
