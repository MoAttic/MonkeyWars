# MonkeyWars Extensions

Design spec for post parity enhancements that sit cleanly on top of the classic ruleset without breaking authentic classic parity.

## Design principles

* Keep classic gameplay rules, stats, and progression intact when extensions are off.
* Build every extension as a generic, clean engine capability rather than a mode specific hack.
* Scale cleanly across arbitrary screen layouts, bot counts, refresh rates, and resolutions.

## Unified human and AI actor architecture (1 to 1 parity)

In the original codebase, human players and AI bots take separate branches for spawning, HUD slots, trial eligibility, and input plumbing. The clean target architecture treats every participant in the match as one uniform actor driven by a pluggable controller:

* One `ActorController` interface produces normalized movement, aim, weapon select, fire, jump, and interact intents each simulation tick.
* Human controllers read keyboard, mouse, or gamepad inputs.
* AI controllers run navigation, target selection, weapon choice, and objective logic through the exact same actor body, physics, health, damage, and weapon state machines.
* Viewports and split screen cameras attach to any actor slot independently of controller type, allowing arbitrary human and bot mixes across any number of screens or spectator cameras.
* Trial progression, scoring, and medal checks evaluate actor team membership and match completion generically without requiring two physical controllers.

## Solo 2P Team Trials and Multiplayer Medals in Singleplayer

### Background

Turok: Rage Wars gates medals behind multi human checks in two places:
* **Multiplayer match medals (`Frontend_AwardMatchAchievements` in `ACHIEVEMENT.c`)**: `Achieve_MatchQualifies()` in `achieve_match_setup.c` checks all 8 roster slots and requires `count >= 2` active **non bot** players (`slot->enabled == 1` and `slot->locked != 1`) who each fired at least 76 counted shots (`g_playerCountedShots[i] >= 76`). Solo play against bots fails that check (`count == 1`), so zero multiplayer medals can unlock in singleplayer.
* **2P Co op Team Trials**: Team Trials require two human controllers to play and earn the Team Trial unlocks.

With 1 to 1 human and AI actors, putting an AI controller in Player 2 makes 2P Team Trials playable solo without special casing trial logic, and qualifying AI opponents or partners under an opt in rule lets solo players earn multiplayer medals fairly against bots.

### Menu UX

* Quickmatch, Create Match and the Trials choose their players on the same two screens. `WARRIORS` shows a row of humans over a row of bots, and both turn from the first frame. Up and down lead through the humans, the bots, `CONTINUE` and `GO BACK`. Left and right take a warrior away or add one, and a press on a row adds one. The screen starts with one human. The Trials start with 0 bots. Quickmatch and Create Match start with 1, or with as many as the match needs. There are 0 to 8 humans, as far as `g_maxWarriors` allows, and the bots make room when a human joins. The cvar `g_maxWarriors` holds the most warriors of a match: 4 by default and 2 to 64. `MAX PLAYERS` on the Multiplayer tab of Game options sets it to 4, 8 or 16, and shows any other number set in the console as it is. Player Select follows and loads a profile for each human, one player after another, before Create Match asks for the map. Quickmatch and a match of bots alone leave it out (`code/ui/screens/headcount.h`). Quickmatch has `ENTER MATCH` in the place of `CONTINUE`, which goes straight into the match. Back leaves for the page before.
* A match has 0 to 8 humans and a Trial at least one. A bot in a Trial plays Player 2 and needs no second controller.
* Player 1 picks the character and the weapon loadout of the bot on the standard pages, after the own ones. The bot is as skilled as the typical opponent of the Trial, the mean tier of its opponents. It keeps its seat over every restart, fights on the side of Player 1 and its goals are wins of Player 1. The turrets of the two never fire at each other. Without teams the hits of the bot never harm Player 1, and with friendly fire off those of Player 1 spare the bot too. In Frag Tag the bot guards Player 1 as the monkey and goes first for the players that hunt Player 1 or stand near.
* In single screen solo play, Player 1 uses the full viewport by default (no wasted half screen), with an optional picture in picture or split view toggle if the player wants to watch the AI partner.
* Standard 2P local co op remains one click whenever two humans join, and online or LAN co op slots into the same second actor controller later.

### Proposed AI partner difficulty and game design

A naive bot partner makes Team Trials either impossible (feeding kills to enemy teams) or trivial (an aimbot carrying an idle player). Balanced design options to tune and playtest:

* **Skill matching**: an optional manual skill picker (`EASY`, `MEDIUM`, `HARD`) clearly marked on the Trial card.
* **No free carries**: in Team Frag or Capture trials, weight the AI partner toward supportive behavior (staying near the human, contesting objectives, defending the flag or monkey carrier, sharing aggro) rather than solo wiping the map at 100 percent accuracy.
* **Fair medal credit**: solo AI partner runs earn the exact same Team Trial completion and medals as 2P co op when played at or above the Trial default skill tier. An optional stats tag records whether a Team Trial was cleared with a human partner or an AI partner without gating unlocks.
* **Quick teammate commands (future enhancement)**: lightweight radial or hotkey callouts (`FOLLOW`, `HOLD`, `ATTACK`, `DEFEND`) feed directly into the unified AI controller goal weight without touching core actor code.

## Phased rollout

1. Refactor player and bot loops behind one unified `ActorController` and viewport binding layer.
2. Enable `AI PARTNER` on 2P Team Trials with full single screen viewport and default tier matched bot skill.
3. Expose arbitrary human plus bot viewport multiplexing across Quick Match, Arcade, spectator, and demo modes.
