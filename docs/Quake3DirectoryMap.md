# Quake 3 directory map

Targets for the [migration plan](Quake3Migration.md). Sources are under `code/game/src`, targets under `code`.
File counts include tests that sit in a source directory.

## Phase 1, 12 files

| Source | Files | Target |
|---|---|---|
| AWARDS/AWARDS.c | 1 | `game/g_awards.c`, badge art to `cgame/cg_awards.c` |
| AWARDS/CAREER.c | 1 | `game/g_career.c` |
| AWARDS/OBSERVER.c, CARTRIDGE_MEMORY.c | 2 | `client/cl_observer.c` |
| PLAYERSTORE | 2 | `game/g_player_store.c`, `ui/ui_honors_player.c` |
| TRIALS | 3 | `game/g_trials.c`, `g_trials_drops.c`, `g_trials_match.c` |
| NET | 3 | `server/sv_game.c`, `sv_snapshot.c`, `client/cl_game.c`, `qcommon/msg_usercmd.c` |

## Phase 2, 102 files

| Source | Files | Target |
|---|---|---|
| MENU/TITLE, ROUTER, OPTIONS, OPTIONSCENE, OPTIONTRANSITION, SETTINGS, EXTRAOPTIONS | 8 | `ui/ui_main.c`, `ui_options.c`, `ui_cheats.c` |
| MENU/PAK, HONORS, CHARACTER_UNLOCKS, MODELS, SELECTION, PLAYER, LEVEL, OVERLAY | 13 | `ui/ui_saves.c`, `ui_honors.c`, `ui_characters.c`, `ui_players.c`, `ui_trials.c` |
| MENU/TRACK, TRACK_ANGLES | 15 | `cgame/cg_camera_track.c` |
| MENU/ITEMS | 19 | `ui/ui_items.c`, index tables to `qcommon/com_gamedata.c` |
| MENU/GFX | 2 | `renderer/r_rect.c` |
| FRONTEND/EQUIP, JOIN, MATCH, MENU_CHOICE, PLAYERCOUNT, SETUP, TEAM_ASSIGN, RANDOM | 22 | `ui/ui_setup.c`, `ui_join.c`, `ui_loadout.c`, `game/g_team.c` |
| FRONTEND/RESULTS, STATS, STAGE, MATCH_REASON, ACHIEVEMENT | 13 | `ui/ui_results.c`, `ui_stats.c`, `ui_stage.c`, `game/g_trials.c` |
| FRONTEND/PREVIEW, MODEL, SCREEN.c | 7 | `ui/ui_preview.c`, `ui_screen.c` |
| FRONTEND/PAUSE | 2 | `ui/ui_pause.c`, `game/g_pause.c` |
| ITEMMENU | 1 | `ui/ui_itemmenu.c` |

## Phase 3, 15 files

| Source | Files | Target |
|---|---|---|
| ONSCRN | 10 | `cgame/cg_draw.c`, `cg_text.c`, `renderer/r_2d.c` |
| FX | 5 | `cgame/cg_effects.c`, `cg_marks.c` |

## Phase 4, 51 files

| Source | Files | Target |
|---|---|---|
| ACHIEVE | 6 | `game/g_unlocks.c`, `g_match_rewards.c`, `g_results.c` |
| OVLGAME/PLAYER, MATCH, OVLGAME, CONTROLLER, DIRECTION | 8 | `game/g_client.c`, `g_match.c`, `client/cl_input.c` |
| OVLGAME/SCENE | 11 | `game/g_spawn.c`, `qcommon/cm_load.c`, `renderer/r_world.c` |
| OVLGAME/HUD, EFFECT, DYNLIGHT | 3 | `cgame/cg_draw.c`, `cg_effects.c`, `renderer/r_dlight.c` |
| PICKUP | 6 | `game/g_items.c`, `bg_misc.c`, `cgame/cg_items.c` |
| FIGHTER | 10 | `cgame/cg_players.c`, `cg_ragdoll.c`, `cg_player_sounds.c`, `game/g_spawn.c` |
| ARMS | 5 | `game/g_weapon_pack.c`, `g_missile_pack.c`, `cgame/cg_weapons.c` |
| WEAPONS | 2 | `cgame/tests` |

`code/fighter` already exists. The FIGHTER wave chooses between it and `code/cgame` before it starts.

## Phase 5, 37 files

| Source | Files | Target |
|---|---|---|
| DATA/NATIVE | 22 | Audio to `client`, effects to `cgame`, menu and frontend to `ui`, the rest to `game` or `qcommon` |
| DATA/COMMON, ENEMY, FRONTEND, OVERLAYS, ARENA_CATALOGUE | 15 | The module that reads each table, arenas to `qcommon/com_arenas.c` |

## Phase 6, 165 files

| Source | Files | Target |
|---|---|---|
| AI/NAV | 47 | `game/ai_main.c`, `ai_move.c`, `ai_goal.c`, `ai_route.c`, `ai_weapon.c` |
| AI/PLAYER, PLAYERAI, PLAYERPROFILE | 53 | `game/bg_pmove.c`, `g_active.c`, `g_combat.c`, `g_profile.c` |
| AI/PLAYER_UPDATEPLAYERCAMERA | 1 | `cgame/cg_view.c` |
| AI/WEAPON, WEAPONAI, WEAPONSHAKE | 16 | `game/g_weapon.c`, `bg_weapons.c`, `cgame/cg_view.c` |
| AI/DEVICES, ENEMIES, BARREL | 26 | `game/g_mover.c`, `g_trigger.c`, `g_turret.c`, `g_barrel.c` |
| AI/CHICKEN, CTEAMSELECT | 2 | `game/g_chicken.c`, `ui/ui_teamselect.c` |
| CAMERA | 20 | `cgame/cg_view.c`, `cg_screenfx.c`, `renderer/r_sky.c` |

## Phase 7, 233 files

| Source under ENGINE | Files | Target |
|---|---|---|
| CACHE, PPDECOM | 24 | `qcommon/com_memory.c`, `com_resource.c` |
| SCENE, VISDATA, MAP | 29 | `renderer/r_scene.c`, `r_world.c`, `qcommon/cm_load.c` |
| GEOMETRY, LIGHTING, GDYNLIGHT, MATTABLE, GREGION, TEXTLOAD | 27 | `renderer/r_mesh.c`, `r_light.c`, `r_shader.c`, `r_image.c` |
| INSTANCE | 33 | `game/g_entity.c`, `renderer/r_model.c`, `cgame/cg_ents.c` |
| ANIM, ANIMPOOL | 18 | `qcommon/com_anim.c`, `cgame/cg_anim.c` |
| UNICOL | 23 | `qcommon/cm_trace.c`, `cm_patch.c`, `cgame/cg_cinema.c` |
| PARTICLE | 13 | `cgame/cg_particles.c`, `cg_localents.c` |
| GAMEFLOW folder and GAMEFLOW.c, GHOT.c | 30 | `game/g_main.c`, `g_public.c`, `client/cl_main.c`, `cgame/cg_screen.c` |
| EVENTS, LINK, LEVEL, DEFS, LISTS, TENGINE | 19 | `game/g_trigger.c`, `g_target.c`, `g_combat.c`, `g_utils.c` |
| CINEMA | 1 | `client/cl_cin.c` |
| GRAPHU64 | 6 | `qcommon/com_matrix.c` |
| CONTPAD, CONTROL, RUMBLE | 10 | `client/cl_input.c`, `cl_rumble.c` |
