# Achievements of a mod or pack

A mod and an additive pack may bring achievements of their own in `data/<id>/achievements.json`, with the mod id or the pack id. The
file is data alone, and the [sample mod](../Modding.md#sample-mod) holds one:

```json
{
  "game": "arcade",
  "achievements": [
    {"id": "arcade.first_win", "name": "INSERT COIN", "goal": "WIN A MATCH WITH THIS MOD",
     "badge": "textures/arcade/first_win.png", "metal": "bronze", "counter": "match.wins", "target": 1}
  ]
}
```

| Member | Meaning |
|---|---|
| `game` | the mod id or the pack id |
| `id` | that word, a dot and a name of your choice |
| `name`, `goal` | what the player reads. The menus show capitals |
| `badge` | the path of a PNG in the mod or pack, best `textures/<id>/<name>.png` and 32 by 32. The game draws it on a round steel medal of 16 by 18, and clear parts show the steel. A PNG of 16 by 18 is taken as the whole medal. It may be left out |
| `metal` | the rim of the medal when it turns: `bronze`, `steel` or `gold` |
| `model` | the path of a GLB, `models/<name>.glb`, in place of the coin in the large window. It may be left out |
| `counter`, `target` | the counter that unlocks it, and the value it has to reach |

The game counts these for a mod while it is active, and for a pack when a match uses its arena or a fighter of it:

| Counter | Counts |
|---|---|
| `match.played`, `match.wins`, `match.kills` | the finished matches, the wins and the kills in them |
| `trials.floor` | the highest floor of a run through a Trials map of the pack |

No text holds a quote, a backslash or a control character. A file with one wrong entry is left out as a whole, with the reason on
stderr. The progress is kept in
`achievements/player1.json` in the user folder, for Player 1 alone, and stays there when the mod is gone. Nothing of it goes to a
Controller Pak. New awards show on the results screen, and all of them under **Honors**, **Player Awards** after a press of the button on
the strap. An award that is not earned shows the same medal in dark steel.
