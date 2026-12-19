# MonkeyWars Extensions

Design spec for post parity enhancements that sit cleanly on top of the classic N64 ruleset without breaking authentic classic parity.

## Design principles

* Keep classic N64 gameplay rules, stats, and progression intact when extensions are off.
* Build every extension as a generic, clean engine capability rather than a mode specific hack.
* Scale cleanly across arbitrary screen layouts, bot counts, refresh rates, and resolutions.

## Unified human and AI actor architecture (1 to 1 parity)

In the original N64 codebase, human players and AI bots take separate branches for spawning, HUD slots, trial eligibility, and input plumbing. The clean target architecture treats every participant in the match as one uniform actor driven by a pluggable controller:

* One `ActorController` interface produces normalized movement, aim, weapon select, fire, jump, and interact intents each simulation tick.
* Human controllers read keyboard, mouse, or gamepad inputs.
* AI controllers run navigation, target selection, weapon choice, and objective logic through the exact same actor body, physics, health, damage, and weapon state machines.
* Viewports and split screen cameras attach to any actor slot independently of controller type, allowing arbitrary human and bot mixes across any number of screens or spectator cameras.
* Trial progression, scoring, and medal checks evaluate actor team membership and match completion generically without requiring two physical controllers.

## Solo 2P Team Trials and Multiplayer Medals in Singleplayer

### Background

Turok: Rage Wars gates medals behind multi human checks in two places:
* **Multiplayer match medals (`Frontend_AwardMatchAchievements` in `ACHIEVEMENT.c`)**: `Achieve_MatchQualifies()` in `achieve_match_setup.c` checks all 8 roster slots and requires `count >= 2` active **non bot** players (`slot->m_IsBot != 1`) who each fired at least 76 counted shots (`g_playerCountedShots[i] >= 76`). Solo play against bots fails that check (`count == 1`), so zero multiplayer medals can unlock in singleplayer.
* **2P Co op Team Trials**: Team Trials require two human controllers to play and earn the Team Trial unlocks.

With 1 to 1 human and AI actors, putting an AI controller in Player 2 makes 2P Team Trials playable solo without special casing trial logic, and qualifying AI opponents or partners under an opt in rule lets solo players earn multiplayer medals fairly against bots.

### Proposed menu UX

* In the Trials select screen, Team Trials (2P Co op) stays visible even when only one human controller is connected.
* Selecting a Team Trial with one human opens a clean Partner selector right inside the pre match setup panel with options: `HUMAN (P2)` when a second controller is active, or `AI PARTNER` with selectable character and bot skill.
* In single screen solo play, Player 1 uses the full viewport by default (no wasted half screen), with an optional picture in picture or split view toggle if the player wants to watch the AI partner.
* Standard 2P local co op remains one click whenever two humans join, and online or LAN co op slots into the same second actor controller later.

### Proposed AI partner difficulty and game design

A naive bot partner makes Team Trials either impossible (feeding kills to enemy teams) or trivial (an aimbot carrying an idle player). Balanced design options to tune and playtest:

* **Skill matching**: default the AI partner skill to match the Trial tier (Easy on early nodes, Medium on mid nodes, Hard on late nodes), with an optional manual skill picker (`EASY`, `MEDIUM`, `HARD`) clearly marked on the Trial card.
* **No free carries**: in Team Frag or Capture trials, weight the AI partner toward supportive behavior (staying near the human, contesting objectives, defending the flag or monkey carrier, sharing aggro) rather than solo wiping the map at 100 percent accuracy.
* **Fair medal credit**: solo AI partner runs earn the exact same Team Trial completion and medals as 2P co op when played at or above the Trial default skill tier. An optional stats tag records whether a Team Trial was cleared with a human partner or an AI partner without gating unlocks.
* **Quick teammate commands (future enhancement)**: lightweight radial or hotkey callouts (`FOLLOW`, `HOLD`, `ATTACK`, `DEFEND`) feed directly into the unified AI controller goal weight without touching core actor code.

## Phased rollout

1. Complete Fast3D removal and native Quake 3 style renderer cutover.
2. Refactor player and bot loops behind one unified `ActorController` and viewport binding layer.
3. Enable `AI PARTNER` on 2P Team Trials with full single screen viewport and default tier matched bot skill.
4. Expose arbitrary human plus bot viewport multiplexing across Quick Match, Arcade, spectator, and demo modes.
