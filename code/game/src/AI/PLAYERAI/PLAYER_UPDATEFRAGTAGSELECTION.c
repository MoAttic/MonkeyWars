#include "PORT/STORAGE_VIEW.H"
#include <stddef.h>
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "PORT/UI_OPTIONS.H"
#include "PORT/RUNNER_MATCH.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_ROUND_RULES.H"
#include "COMMON/LOADOUT.H"
#include "TYPES.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/SELF.H"
#include "COMMON/VIEWFLAGS.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "RENDER/PLAYER_SPAWN_PLACEMENT.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/WORLD.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "WEAPONS/WEAPONAI_DRAWREDMARKERQUAD.H"
#include "COMMON/GAME_SESSION.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/SETN64_GETPACKSECTION.H"
#include "COMMON/TRIPLE.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"

extern void Playerai_EndRound(void *);
s32 Player_CheckTotalScoreWin(Root *);
s32 Player_CheckTeamPointWin(struct World *);

/* 80225D10_4.CPP */

/* Updates round state, player health and round-start presentation. */

typedef struct FragTagPlayerStateView FragTagCandidatePlayerView;

typedef struct FragTagSelectionProfileView FragTagCandidateProfileView;

typedef struct FragTagPlayerInputView FragTagSelectedPlayerView;

typedef struct FragTagCameraStateView FragTagCameraView;

typedef struct FragTagTeamProfileView FragTagSelectedTeamProfileView;

typedef struct FragTagAssignmentProfileView FragTagPreviousProfileView;

void TeamSelect_EmptyWeaponWheelHook(void);

void Playerai_InitializePlayerHealth(void *);

void * Playerai_GetPlayerByIndex(void *, u32);

void * Playerai_GetEligiblePlayerByIndex(void *, u32);

 /* extern */
/* Provider passes the position identity as a 32-bit address; see SoundElement_PlaySoundAtPosition_PlayerUpdatefragtagselection
 * and the published Weapon_UpdateIdleWeaponSelection caller. */

/* Advances an elimination round when rule g_resultReplayPending is on and not paused (Cinema_IsSequenceActive,
   Cinema_IsSequenceInWindow): counts the players still in, clears g_ctfWaitingPlayerFlag while one is waiting, then by the
   round state at 0x84 of g_matchRoundCounters revives the first waiting player (crediting a point in state 1,
   scheduling g_ctfMode = 3 otherwise) or moves to state 2, and ends the round through Playerai_EndRound
   when Player_CheckTeamPointWin_PlayerUpdatefragtagselection reports it over. */

extern u8 g_gameControllerMode; /* MIXED Player_UpdateFragTagSelection */
extern u8 g_playerHudSpriteMode; /* MIXED Player_UpdateFragTagSelection */

/* The monkey assignment icon (sprite 507) is a HUD element. The original cartridge drew it from inside this world
   update, which broke the 3D world span of the frame (a mid frame target seal on the native renderer, lost lighting
   state in Enhanced mode). The update now only queues where the icon goes, one slot per view, and the HUD pass of that
   view draws it through Player_DrawFragTagAssignmentIcon. A request is drawn once, then dropped, so the icon keeps
   the cadence the update gave it. */
#define FRAGTAG_ICON_SLOTS 8
typedef struct FragTagIconRequest {
    const void *view;
    s16 x;
    s16 y;
    f32 scaleX;
    f32 scaleY;
} FragTagIconRequest;
static FragTagIconRequest s_fragTagIcons[FRAGTAG_ICON_SLOTS];

/* Queues the icon for a view, replacing that view's earlier request. A full table drops the request. */
static void FragTag_QueueAssignmentIcon(const void *view, s16 x, s16 y, f32 scaleX, f32 scaleY) {
    FragTagIconRequest *slot = 0;
    s32 i;
    for (i = 0; i < FRAGTAG_ICON_SLOTS; i++) {
        if (s_fragTagIcons[i].view == view) {
            slot = &s_fragTagIcons[i];
            break;
        }
        if ((slot == 0) && (s_fragTagIcons[i].view == 0)) {
            slot = &s_fragTagIcons[i];
        }
    }
    if (slot == 0) {
        return;
    }
    slot->view = view;
    slot->x = x;
    slot->y = y;
    slot->scaleX = scaleX;
    slot->scaleY = scaleY;
}

/* HUD pass: draws and clears the icon queued for this view. */
void Player_DrawFragTagAssignmentIcon(const void *view) {
    s32 i;
    for (i = 0; i < FRAGTAG_ICON_SLOTS; i++) {
        FragTagIconRequest *slot = &s_fragTagIcons[i];
        if ((slot->view != 0) && (slot->view == view)) {
            slot->view = 0;
            OnScreen_DrawSpriteResource(507, 0, slot->x, slot->y, slot->scaleX, slot->scaleY, 1, (0xffffff00u | (u8)((s32) g_playerHudSpriteMode)));
        }
    }
}

void Player_UpdateFragTagSelection(s8 *world) {
    CGameStatus *initial_rules;
    CGameStatus *select_rules;
    CGameStatus *case2_rules;
    CGameStatus *case3_entry;
    CGameStatus *case3_loop;
    CGameStatus *case4_entry;
    CGameStatus *case6_entry;
    CGameStatus *case4_loop;
    CGameStatus *case6_active_rules;
    CGameStatus *rules;
    u32 state;
    s32 restoredHealth;
    s32 unusedRotatingWord;
    s32 unusedChosenWord;
    s32 unusedFlippedWord;
    f32 scaled6x;
    f32 scaled6y;
    f32 scaled5x;
    f32 scaled5y;
    f32 scaled_x4;
    f32 scaled_y4;
    f32 scaled_x;
    f32 scaled_y;
    f32 banner_half;
    f32 banner_size;
    f32 allPlayersViewWidth;
    f32 allPlayersScaleX;
    f32 rotatingViewHeight;
    f32 rotatingScaleY;
    f32 chosenViewHeight;
    f32 chosenScaleY;
    f32 flippedViewWidth;
    f32 flippedScaleX;
    f32 allPlayersViewHeight;
    f32 allPlayersScaleY;
    f32 rotatingViewWidth;
    f32 chosenViewWidth;
    f32 flippedViewHeight;
    f32 flippedScaleY;
    s32 nextRotatingPosition;
    s32 nextChosenPosition;
    s32 selectionMode;
    s32 eligiblePlayerCount;
    s32 remainingFlipTicks;
    s32 ruleOrRandomValue; /* Reused for each initialized rule and actor-kind result in the health loops. */
    s32 randomPlayerQuotient;
    s32 nextChosenIndex;
    s32 selectedPlayerIndex;
    s8 unusedRotatingByte;
    s8 unusedChosenByte;
    s8 initialCharacter;
    s8 flippedCharacter;
    s32 playerIndex;
    FragTagSelectedTeamProfileView *rotatingPlayerProfile;
    FragTagSelectedTeamProfileView *chosenPlayerProfile;
    PlayerCameraTargetView *allPlayersView;
    FragTagCameraView *rotatingView;
    FragTagCameraView *chosenView;
    FragTagCameraView *flippedView;
    FragTagSelectedPlayerView *flippedPlayer;
    FragTagCandidatePlayerView *player;
    FragTagSelectedPlayerView *rotatingPlayer;
    FragTagSelectedPlayerView *chosenPlayer;
    FragTagCandidateProfileView *playerProfile;
    FragTagPreviousProfileView *priorFlipProfile;
    FragTagSelectedTeamProfileView *flippedProfile;

    if ((Cinema_IsSequenceActive() == 0) && (Cinema_IsSequenceInWindow() == 0) && ((initial_rules = &g_gameSettings.counters)->m_bFragTagOn != 0)) {
        if ((Player_CheckTotalScoreWin(world) != 0) && (initial_rules->elapsed == 0)) {
            Playerai_EndRound(world);
            return;
        }
        eligiblePlayerCount = Playerai_CountEligiblePlayers(world);
        if (eligiblePlayerCount > 0) {
            state = g_fragTagSelectionState;
            switch (state) {
            case 0:
            default:
                Playerai_ClearPlayerResetFlags(world);
                Playerai_ResetAllPlayerHealth(world);
                g_fragTagSelectionState = 1;
                return;
            case 1:
                Playerai_ResetAllPlayerHealth(world);
                if (eligiblePlayerCount > 0) {
                    selectionMode = (select_rules = &g_gameSettings.counters)->m_FragTagSelectionType;
                    if (selectionMode == 3) {
                        ruleOrRandomValue = Graphu64_NextRandom();
                        randomPlayerQuotient = ruleOrRandomValue / eligiblePlayerCount;
                        if (eligiblePlayerCount == 0) {

                        }
                        if ((eligiblePlayerCount == -1) && (randomPlayerQuotient == 0x80000000)) {

                        }
                        selectedPlayerIndex = ruleOrRandomValue % eligiblePlayerCount;
                        select_rules->m_FragTagMode = selectionMode;
                        select_rules->m_FragTagPlayerChosen = selectedPlayerIndex;
                        select_rules->m_FragTagPlayerPos = selectedPlayerIndex;
                        return;
                    } else {
                        nextChosenIndex = select_rules->m_FragTagPlayerChosen + 1;
                        if (eligiblePlayerCount == 0) {

                        }
                        if ((eligiblePlayerCount == -1) && ((nextChosenIndex / eligiblePlayerCount) == 0x80000000)) {

                        }
                        selectedPlayerIndex = nextChosenIndex % eligiblePlayerCount;
                        select_rules->m_FragTagMode = 4;
                        select_rules->m_FragTagPlayerChosen = selectedPlayerIndex;
                        select_rules->m_FragTagPlayerPos = selectedPlayerIndex;
                        return;
                    }
                }
                goto state_end;
            case 2:
                if (eligiblePlayerCount > 0) {
                    (case2_rules = &g_gameSettings.counters)->m_FragTagMode = 5;
                    case2_rules->m_FragTagFlipTimer = 225;
                    case2_rules->m_FragTagPlayerPos = (s32) case2_rules->m_FragTagPlayerChosen;
                }
                Playerai_ResetAllPlayerHealth(world);
                return;
            case 5:                                 /* switch 1 */
                playerIndex = 0;
                if (eligiblePlayerCount >= 0) {
                    banner_half = g_fragTagRotatingBannerHalfWidth;
                    banner_size = g_fragTagRotatingBannerSize;
                    do {
                        player = Playerai_GetPlayerByIndex(world, playerIndex);
                        if (player != 0) {
#if __SIZEOF_POINTER__ > 4
                            playerProfile = GUEST_GET(player->profile, FragTagCandidateProfileView *);
#else
#line 211
                            playerProfile = player->profile;
#endif
#line 212
                            if (playerProfile->assigned == 0) {
#if __SIZEOF_POINTER__ > 4
                                allPlayersView = GUEST_GET(player->view, PlayerCameraTargetView *);
#else
#line 213
                                allPlayersView = player->view;
#endif
#line 214
                                if ((allPlayersView != 0) && (allPlayersView->disabled == 0)) {
                                    allPlayersViewWidth = allPlayersView->viewportWidth;
                                    allPlayersViewHeight = allPlayersView->viewportHeight;
                                    scaled5x = allPlayersViewWidth * banner_half;
                                    scaled5y = allPlayersViewHeight * banner_half;
                                    allPlayersScaleX = allPlayersViewWidth / (f32) g_hudReferenceViewportWidth;
                                    allPlayersScaleY = allPlayersViewHeight / (f32) g_hudReferenceViewportHeight;
                                    FragTag_QueueAssignmentIcon(allPlayersView, (s16) (s32) ((allPlayersView->viewportX + scaled5x) - (allPlayersScaleX * banner_size)), (s16) (s32) ((allPlayersView->viewportY + scaled5y) - (allPlayersScaleY * banner_size)), allPlayersScaleX, allPlayersScaleY);
                                }
#if __SIZEOF_POINTER__ > 4
                                GUEST_GET(player->profile, struct FragTagActiveProfileView *)->fragTagEnabled = 1;
#else
#line 224
                                player->profile->fragTagEnabled = 1;
#endif
#line 225
                                switch (g_fragTagSelectSoundVariant) {
                                case 0:
#if __SIZEOF_POINTER__ > 4
                                    SoundElement_PlaySoundAtPosition(6305, player->position, GUEST_WORD(s32, &player->position), -1);
                                    break;
                                case 1:
                                    SoundElement_PlaySoundAtPosition(6505, player->position, GUEST_WORD(s32, &player->position), -1);
                                    break;
                                case 2:
                                    SoundElement_PlaySoundAtPosition(6405, player->position, GUEST_WORD(s32, &player->position), -1);
#else
#line 227
                                    SoundElement_PlaySoundAtPosition(6305, player->position, (s32)&player->position, -1);
                                    break;
                                case 1:
                                    SoundElement_PlaySoundAtPosition(6505, player->position, (s32)&player->position, -1);
                                    break;
                                case 2:
                                    SoundElement_PlaySoundAtPosition(6405, player->position, (s32)&player->position, -1);
#endif
#line 234
                                    break;
                                }
                                TeamSelect_EmptyWeaponWheelHook();
                                player->reserved11B4 = 0;
                                Actor_RequestActorState(&player->bodyStateStorage, &player->weaponStateStorage, 1);
                                Player_PlacePlayerAtSpawnPoint(player, player->spawnPoint, 0, 1);
                                Playerai_InitializePlayerHealth(player);
                                player->health = (s32) g_playerRespawnHealth;
                            } else {
                                if ((g_selectedProfileHealthOptionEnabled != 0) && (playerProfile->selected != 0)) {
                                    initialCharacter = playerProfile->team;
                                    if (initialCharacter == 11) {
                                    restoredHealth = 0x19000;
                                    } else if (initialCharacter == 12) {
                                    restoredHealth = 0x19000;
                                    } else if (initialCharacter == 14) {
                                    restoredHealth = 76800;
                                    } else if (initialCharacter == 13) {
                                    restoredHealth = 76800;
                                    } else {
#if __SIZEOF_POINTER__ > 4
                                        restoredHealth = GUEST_GET(player->model, struct FragTagActorModelView *)->modelId << 8;
#else
#line 254
                                        restoredHealth = player->model->modelId << 8;
#endif
#line 255
                                    }
                                } else {
#if __SIZEOF_POINTER__ > 4
                                    restoredHealth = GUEST_GET(player->model, struct FragTagActorModelView *)->modelId << 8;
#else
#line 257
                                    restoredHealth = player->model->modelId << 8;
#endif
#line 258
                                }
                                if ((g_gameControllerMode == 1) && (player->computerControlled == 0)) {
                                    restoredHealth += g_characterHealthBonuses[player->playerIndex].value;
                                }
                                player->health = restoredHealth;
                                player->restoredHealth = restoredHealth;
                            }
                        }
                        playerIndex += 1;
                    } while (eligiblePlayerCount >= (s32) playerIndex);
                }
                Playerai_ClearPlayerResetFlags(world);
                g_fragTagSelectionState = 6;
                return;
            case 3:
                case3_entry = &g_gameSettings.counters;
                if (eligiblePlayerCount == 0) {

                }
                if ((eligiblePlayerCount == -1) && (((s32) case3_entry->m_FragTagPlayerPos / eligiblePlayerCount) == 0x80000000)) {

                }
                case3_entry->m_FragTagFlipTimer = 0;
                rotatingPlayer = Playerai_GetEligiblePlayerByIndex(world, (u32) ((s32) case3_entry->m_FragTagPlayerPos % eligiblePlayerCount));
#if __SIZEOF_POINTER__ > 4
                rotatingView = GUEST_GET(rotatingPlayer->view, FragTagCameraView *);
#else
#line 282
                rotatingView = rotatingPlayer->view;
#endif
#line 283
                if ((rotatingView != 0) && (rotatingView->disabled == 0)) {
                    rotatingViewWidth = rotatingView->viewportWidth;
                    rotatingViewHeight = rotatingView->viewportHeight;
                    scaled_x = rotatingViewWidth * g_fragTagRotatingViewCenterScale;
                    scaled_y = rotatingViewHeight * g_fragTagRotatingViewCenterScale;
                    rotatingScaleY = rotatingViewHeight / (f32) g_hudReferenceViewportHeight;
                    FragTag_QueueAssignmentIcon(rotatingView, (s16) (s32) ((rotatingView->viewportX + scaled_x) - ((rotatingViewWidth / (f32) g_hudReferenceViewportWidth) * g_fragTagRotatingViewIconOffset)), (s16) (s32) ((rotatingView->viewportY + scaled_y) - (rotatingScaleY * g_fragTagRotatingViewIconOffset)), (rotatingViewWidth / (f32) g_hudReferenceViewportWidth), rotatingScaleY);
                }
                rules = &g_gameSettings.counters;
                nextRotatingPosition = rules->m_FragTagPlayerPos + 1;
                rules->m_FragTagPlayerPos = nextRotatingPosition;
                if (nextRotatingPosition >= (((5 - eligiblePlayerCount) * 20) - rules->m_FragTagPlayerChosen)) {
                    Playerai_ClearPlayerResetFlags(world);
                    rules->m_FragTagMode = 7;
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(rotatingPlayer->profile, struct FragTagActiveProfileView *)->fragTagEnabled = 1U;
#else
#line 298
                    rotatingPlayer->profile->fragTagEnabled = 1U;
#endif
#line 299
                    switch (g_fragTagSelectSoundVariant) {
                    case 0:
#if __SIZEOF_POINTER__ > 4
                        SoundElement_PlaySoundAtPosition(6305, rotatingPlayer->position, GUEST_WORD(s32, &rotatingPlayer->position), -1);
                        break;
                    case 1:
                        SoundElement_PlaySoundAtPosition(6505, rotatingPlayer->position, GUEST_WORD(s32, &rotatingPlayer->position), -1);
                        break;
                    case 2:
                        SoundElement_PlaySoundAtPosition(6405, rotatingPlayer->position, GUEST_WORD(s32, &rotatingPlayer->position), -1);
#else
#line 301
                        SoundElement_PlaySoundAtPosition(6305, rotatingPlayer->position, (s32)&rotatingPlayer->position, -1);
                        break;
                    case 1:
                        SoundElement_PlaySoundAtPosition(6505, rotatingPlayer->position, (s32)&rotatingPlayer->position, -1);
                        break;
                    case 2:
                        SoundElement_PlaySoundAtPosition(6405, rotatingPlayer->position, (s32)&rotatingPlayer->position, -1);
#endif
#line 308
                        break;
                    }
                    TeamSelect_EmptyWeaponWheelHook();
                    rotatingPlayer->reserved11B4 = 0;
                    Actor_RequestActorState(&rotatingPlayer->bodyStateStorage, &rotatingPlayer->weaponStateStorage, 1);
                    Player_PlacePlayerAtSpawnPoint(rotatingPlayer, rotatingPlayer->spawnPoint, 0, 1);
                    Playerai_InitializePlayerHealth(rotatingPlayer);
                }
                playerIndex = 0;
                if (eligiblePlayerCount >= 0) {
#if __SIZEOF_POINTER__ > 4
                    rotatingPlayerProfile = GUEST_GET(rotatingPlayer->profile, FragTagSelectedTeamProfileView *);
#else
#line 318
                    rotatingPlayerProfile = rotatingPlayer->profile;
#endif
#line 319
                    case3_loop = &g_gameSettings.counters;
                    do {
                        if (rotatingPlayerProfile->fragTagEnabled != 0) {
                            rotatingPlayer->health = (s32) case3_loop->mask;
                        } else {
                            ruleOrRandomValue = g_selectedProfileHealthOptionEnabled;
                            if ((ruleOrRandomValue != 0) && (rotatingPlayerProfile->selected != 0)) {
                                ruleOrRandomValue = rotatingPlayerProfile->team;
                                if (ruleOrRandomValue == 11) {
                                    restoredHealth = 0x19000;
                                    } else if (ruleOrRandomValue == 12) {
                                    restoredHealth = 0x19000;
                                    } else if (ruleOrRandomValue == 14) {
                                    restoredHealth = 76800;
                                    } else if (ruleOrRandomValue == 13) {
                                    restoredHealth = 76800;
                                    } else {
#if __SIZEOF_POINTER__ > 4
                                        restoredHealth = GUEST_GET(rotatingPlayer->model, struct FragTagActorModelView *)->modelId << 8;
#else
#line 336
                                        restoredHealth = rotatingPlayer->model->modelId << 8;
#endif
#line 337
                                    }
                            } else {
#if __SIZEOF_POINTER__ > 4
                                restoredHealth = GUEST_GET(rotatingPlayer->model, struct FragTagActorModelView *)->modelId << 8;
#else
#line 339
                                restoredHealth = rotatingPlayer->model->modelId << 8;
#endif
#line 340
                            }
                            ruleOrRandomValue = g_gameControllerMode;
                            if ((ruleOrRandomValue == 1) && (rotatingPlayer->computerControlled == 0)) {
                                restoredHealth += g_characterHealthBonuses[rotatingPlayer->playerIndex].value;
                            }
                            rotatingPlayer->health = restoredHealth;
                            rotatingPlayer->restoredHealth = restoredHealth;
                        }
                        playerIndex += 1;
                    } while (eligiblePlayerCount >= playerIndex);
                    return;
                }
                goto state_end;
            case 4:
                case4_entry = &g_gameSettings.counters;
                if (eligiblePlayerCount == 0) {

                }
                if ((eligiblePlayerCount == -1) && (((s32) case4_entry->m_FragTagPlayerPos / eligiblePlayerCount) == 0x80000000)) {

                }
                case4_entry->m_FragTagFlipTimer = 0;
                chosenPlayer = Playerai_GetEligiblePlayerByIndex(world, (u32) ((s32) case4_entry->m_FragTagPlayerPos % eligiblePlayerCount));
#if __SIZEOF_POINTER__ > 4
                chosenView = GUEST_GET(chosenPlayer->view, FragTagCameraView *);
#else
#line 363
                chosenView = chosenPlayer->view;
#endif
#line 364
                if ((chosenView != 0) && (chosenView->disabled == 0)) {
                    chosenViewWidth = chosenView->viewportWidth;
                    chosenViewHeight = chosenView->viewportHeight;
                    scaled_x4 = chosenViewWidth * g_fragTagChosenViewCenterScale;
                    scaled_y4 = chosenViewHeight * g_fragTagChosenViewCenterScale;
                    chosenScaleY = chosenViewHeight / (f32) g_hudReferenceViewportHeight;
                    FragTag_QueueAssignmentIcon(chosenView, (s16) (s32) ((chosenView->viewportX + scaled_x4) - ((chosenViewWidth / (f32) g_hudReferenceViewportWidth) * g_fragTagChosenViewIconOffset)), (s16) (s32) ((chosenView->viewportY + scaled_y4) - (chosenScaleY * g_fragTagChosenViewIconOffset)), (chosenViewWidth / (f32) g_hudReferenceViewportWidth), chosenScaleY);
                }
                rules = &g_gameSettings.counters;
                nextChosenPosition = rules->m_FragTagPlayerPos + 1;
                rules->m_FragTagPlayerPos = nextChosenPosition;
                if (nextChosenPosition >= (((5 - eligiblePlayerCount) * 20) - rules->m_FragTagPlayerChosen)) {
                    Playerai_ClearPlayerResetFlags(world);
                    rules->m_FragTagMode = 7;
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(chosenPlayer->profile, struct FragTagActiveProfileView *)->fragTagEnabled = 1U;
#else
#line 379
                    chosenPlayer->profile->fragTagEnabled = 1U;
#endif
#line 380
                    switch (g_fragTagSelectSoundVariant) {
                    case 0:
#if __SIZEOF_POINTER__ > 4
                        SoundElement_PlaySoundAtPosition(6305, chosenPlayer->position, GUEST_WORD(s32, &chosenPlayer->position), -1);
                        break;
                    case 1:
                        SoundElement_PlaySoundAtPosition(6505, chosenPlayer->position, GUEST_WORD(s32, &chosenPlayer->position), -1);
                        break;
                    case 2:
                        SoundElement_PlaySoundAtPosition(6405, chosenPlayer->position, GUEST_WORD(s32, &chosenPlayer->position), -1);
#else
#line 382
                        SoundElement_PlaySoundAtPosition(6305, chosenPlayer->position, (s32)&chosenPlayer->position, -1);
                        break;
                    case 1:
                        SoundElement_PlaySoundAtPosition(6505, chosenPlayer->position, (s32)&chosenPlayer->position, -1);
                        break;
                    case 2:
                        SoundElement_PlaySoundAtPosition(6405, chosenPlayer->position, (s32)&chosenPlayer->position, -1);
#endif
#line 389
                        break;
                    }
                    TeamSelect_EmptyWeaponWheelHook();
                    chosenPlayer->reserved11B4 = 0;
                    Actor_RequestActorState(&chosenPlayer->bodyStateStorage, &chosenPlayer->weaponStateStorage, 1);
                    Player_PlacePlayerAtSpawnPoint(chosenPlayer, chosenPlayer->spawnPoint, 0, 1);
                    Playerai_InitializePlayerHealth(chosenPlayer);
                }
                playerIndex = 0;
                if (eligiblePlayerCount >= 0) {
#if __SIZEOF_POINTER__ > 4
                    chosenPlayerProfile = GUEST_GET(chosenPlayer->profile, FragTagSelectedTeamProfileView *);
#else
#line 399
                    chosenPlayerProfile = chosenPlayer->profile;
#endif
#line 400
                    case4_loop = &g_gameSettings.counters;
                    do {
                        if (chosenPlayerProfile->fragTagEnabled != 0) {
                            chosenPlayer->health = (s32) case4_loop->mask;
                        } else {
                            ruleOrRandomValue = g_selectedProfileHealthOptionEnabled;
                            if ((ruleOrRandomValue != 0) && (chosenPlayerProfile->selected != 0)) {
                                ruleOrRandomValue = chosenPlayerProfile->team;
                                if (ruleOrRandomValue == 11) {
                                    restoredHealth = 0x19000;
                                    } else if (ruleOrRandomValue == 12) {
                                    restoredHealth = 0x19000;
                                    } else if (ruleOrRandomValue == 14) {
                                    restoredHealth = 76800;
                                    } else if (ruleOrRandomValue == 13) {
                                    restoredHealth = 76800;
                                    } else {
#if __SIZEOF_POINTER__ > 4
                                        restoredHealth = GUEST_GET(chosenPlayer->model, struct FragTagActorModelView *)->modelId << 8;
#else
#line 417
                                        restoredHealth = chosenPlayer->model->modelId << 8;
#endif
#line 418
                                    }
                            } else {
#if __SIZEOF_POINTER__ > 4
                                restoredHealth = GUEST_GET(chosenPlayer->model, struct FragTagActorModelView *)->modelId << 8;
#else
#line 420
                                restoredHealth = chosenPlayer->model->modelId << 8;
#endif
#line 421
                            }
                            ruleOrRandomValue = g_gameControllerMode;
                            if ((ruleOrRandomValue == 1) && (chosenPlayer->computerControlled == 0)) {
                                restoredHealth += g_characterHealthBonuses[chosenPlayer->playerIndex].value;
                            }
                            chosenPlayer->health = restoredHealth;
                            chosenPlayer->restoredHealth = restoredHealth;
                        }
                        playerIndex += 1;
                    } while (eligiblePlayerCount >= playerIndex);
                    return;
                }
                goto state_end;
            case 6:
                case6_entry = &g_gameSettings.counters;
                remainingFlipTicks = case6_entry->m_FragTagFlipTimer - 1;
                case6_entry->m_FragTagFlipTimer = remainingFlipTicks;
                if (remainingFlipTicks <= 0) {
                    case6_entry->m_FragTagFlipTimer = 0;
                    if (g_pickupSavedMusicPlaybackEnabled != 0) {
                        SoundElement_SetMusicPlaybackEnabled(g_pickupSavedMusicPlaybackEnabled);
                    }
                    playerIndex = 0;
                    banner_half = g_fragTagChosenBannerHalfWidth;
                    banner_size = g_fragTagChosenBannerSize;
                    do {
                        flippedPlayer = Playerai_GetPlayerByIndex(world, playerIndex);
                        if (flippedPlayer != 0) {
#if __SIZEOF_POINTER__ > 4
                            priorFlipProfile = GUEST_GET(flippedPlayer->profile, FragTagPreviousProfileView *);
#else
#line 449
                            priorFlipProfile = flippedPlayer->profile;
#endif
#line 450
                            if (priorFlipProfile->fragTagEnabled == 0) {
#if __SIZEOF_POINTER__ > 4
                                flippedView = GUEST_GET(flippedPlayer->view, FragTagCameraView *);
#else
#line 451
                                flippedView = flippedPlayer->view;
#endif
#line 452
                                if ((flippedView != 0) && (flippedView->disabled == 0)) {
                                    flippedViewWidth = flippedView->viewportWidth;
                                    flippedViewHeight = flippedView->viewportHeight;
                                    scaled6x = flippedViewWidth * banner_half;
                                    scaled6y = flippedViewHeight * banner_half;
                                    flippedScaleX = flippedViewWidth / (f32) g_hudReferenceViewportWidth;
                                    flippedScaleY = flippedViewHeight / (f32) g_hudReferenceViewportHeight;
                                    FragTag_QueueAssignmentIcon(flippedView, (s16) (s32) ((flippedView->viewportX + scaled6x) - (flippedScaleX * banner_size)), (s16) (s32) ((flippedView->viewportY + scaled6y) - (flippedScaleY * banner_size)), flippedScaleX, flippedScaleY);
                                }
#if __SIZEOF_POINTER__ > 4
                                GUEST_GET(flippedPlayer->profile, struct FragTagActiveProfileView *)->fragTagEnabled = 1U;
#else
#line 462
                                flippedPlayer->profile->fragTagEnabled = 1U;
#endif
#line 463
                                switch (g_fragTagSelectSoundVariant) {
                                case 0:
#if __SIZEOF_POINTER__ > 4
                                    SoundElement_PlaySoundAtPosition(6305, flippedPlayer->position, GUEST_WORD(s32, &flippedPlayer->position), -1);
                                    break;
                                case 1:
                                    SoundElement_PlaySoundAtPosition(6505, flippedPlayer->position, GUEST_WORD(s32, &flippedPlayer->position), -1);
                                    break;
                                case 2:
                                    SoundElement_PlaySoundAtPosition(6405, flippedPlayer->position, GUEST_WORD(s32, &flippedPlayer->position), -1);
#else
#line 465
                                    SoundElement_PlaySoundAtPosition(6305, flippedPlayer->position, (s32)&flippedPlayer->position, -1);
                                    break;
                                case 1:
                                    SoundElement_PlaySoundAtPosition(6505, flippedPlayer->position, (s32)&flippedPlayer->position, -1);
                                    break;
                                case 2:
                                    SoundElement_PlaySoundAtPosition(6405, flippedPlayer->position, (s32)&flippedPlayer->position, -1);
#endif
#line 472
                                    break;
                                }
                                TeamSelect_EmptyWeaponWheelHook();
                                flippedPlayer->reserved11B4 = 0;
                                Actor_RequestActorState(&flippedPlayer->bodyStateStorage, &flippedPlayer->weaponStateStorage, 1);
                                Player_PlacePlayerAtSpawnPoint(flippedPlayer, flippedPlayer->spawnPoint, 0, 1);
                                Playerai_InitializePlayerHealth(flippedPlayer);
                            } else {
                                priorFlipProfile->assigned = 0;
#if __SIZEOF_POINTER__ > 4
                                GUEST_GET(flippedPlayer->profile, struct FragTagActiveProfileView *)->fragTagEnabled = 0U;
#else
#line 481
                                flippedPlayer->profile->fragTagEnabled = 0U;
#endif
#line 482
                                Player_PlacePlayerAtSpawnPoint(flippedPlayer, flippedPlayer->spawnPoint, 0, 1);
                            }
#if __SIZEOF_POINTER__ > 4
                            flippedProfile = GUEST_GET(flippedPlayer->profile, FragTagSelectedTeamProfileView *);
#else
#line 484
                            flippedProfile = flippedPlayer->profile;
#endif
#line 485
                            if (flippedProfile->fragTagEnabled != 0) {
                                case6_active_rules = &g_gameSettings.counters;
                                flippedPlayer->health = (s32) case6_active_rules->mask;
                                flippedPlayer->restoredHealth = (s32) case6_active_rules->mask;
                            } else {
                                if ((g_selectedProfileHealthOptionEnabled != 0) && (flippedProfile->selected != 0)) {
                                    flippedCharacter = flippedProfile->team;
                                    if (flippedCharacter == 11) {
                                    restoredHealth = 0x19000;
                                    } else if (flippedCharacter == 12) {
                                    restoredHealth = 0x19000;
                                    } else if (flippedCharacter == 14) {
                                    restoredHealth = 76800;
                                    } else if (flippedCharacter == 13) {
                                    restoredHealth = 76800;
                                    } else {
#if __SIZEOF_POINTER__ > 4
                                        restoredHealth = GUEST_GET(flippedPlayer->model, struct FragTagActorModelView *)->modelId << 8;
#else
#line 501
                                        restoredHealth = flippedPlayer->model->modelId << 8;
#endif
#line 502
                                    }
                                } else {
#if __SIZEOF_POINTER__ > 4
                                    restoredHealth = GUEST_GET(flippedPlayer->model, struct FragTagActorModelView *)->modelId << 8;
#else
#line 504
                                    restoredHealth = flippedPlayer->model->modelId << 8;
#endif
#line 505
                                }
                                if ((g_gameControllerMode == 1) && (flippedPlayer->computerControlled == 0)) {
                                    restoredHealth += g_characterHealthBonuses[flippedPlayer->playerIndex].value;
                                }
                                flippedPlayer->health = restoredHealth;
                                flippedPlayer->restoredHealth = restoredHealth;
                            }
                        }
                        playerIndex += 1;
                    } while ((s32) playerIndex < 8);
                    g_fragTagSelectionState = 7;
                    return;
                }
                goto state_end;
            case 7:
                g_fragTagSelectionClearedFlag = 0;
                goto state_end;
            }
state_end:;
        }
    }
}

static inline void Weapons_CountRelease(s16 *counter) {
    (*counter)++;
}
static inline s32 Weapons_CountPlayersIn(Round *round) {
    ActorNode *node;
    s32 count = 0;
#if __SIZEOF_POINTER__ > 4
    for (node = GUEST_GET(round->players, ActorNode *); node != 0; node = GUEST_GET(node->next, ActorNode *)) {
#else
#line 534
    for (node = round->players; node != 0; node = node->next) {
#endif
#line 535
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(node->scores, struct SubActor *)->waitState == 0) {
#else
#line 535
        if (node->scores->waitState == 0) {
#endif
#line 536
            count += 1;
        }
    }
    return count;
}
static inline ActorNode *Weapons_FindWaitingPlayer(Round *round) {
    ActorNode *node;
#if __SIZEOF_POINTER__ > 4
    for (node = GUEST_GET(round->players, ActorNode *); node != 0; node = GUEST_GET(node->next, ActorNode *)) {
#else
#line 543
    for (node = round->players; node != 0; node = node->next) {
#endif
#line 544
#if __SIZEOF_POINTER__ > 4
        if ((GUEST_GET(node->scores, struct SubActor *)->waitingRequest == 1) || (GUEST_GET(node->scores, struct SubActor *)->waitState == 1)) {
#else
#line 544
        if ((node->scores->waitingRequest == 1) || (node->scores->waitState == 1)) {
#endif
#line 545
            break;
        }
    }
    return node;
}
void Player_ReleaseWaitingPlayer(Round *round) {
    s32 count;
    ActorNode *node;
    CGameStatus *state;
    s32 waiting;
    if ((g_gameSettings.counters.m_bCTFOn != 0) && (Cinema_IsSequenceActive() == 0) && (Cinema_IsSequenceInWindow() == 0)) {
        count = Weapons_CountPlayersIn(round);
        if (count > 0) {
            waiting = Weapons_FindWaitingPlayer(round) != 0;
            if (waiting) {
                g_ctfWaitingPlayerFlag = 0;
            }
            state = &g_gameSettings.counters;
            switch (state->m_CTFMode) {
            case 0:
            default:
                if (count > 0) {
                    node = Weapons_FindWaitingPlayer(round);
                    if (node != 0) {
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(node->scores, struct SubActor *)->waitState = 0;
#else
#line 569
                        node->scores->waitState = 0;
#endif
#line 570
                        g_gameSettings.counters.m_CTFMode = 3;
                    }
                } else {
                    state->m_CTFMode = 2;
                }
                break;
            case 1:
                state->m_CTFMode = 2;
                node = Weapons_FindWaitingPlayer(round);
                if (node != 0) {
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(node->scores, struct SubActor *)->waitState = 0;
#else
#line 580
                    node->scores->waitState = 0;
#endif
#line 581
#if __SIZEOF_POINTER__ > 4
                    Weapons_CountRelease(&GUEST_GET(node->scores, struct SubActor *)->score);
#else
#line 581
                    Weapons_CountRelease(&node->scores->score);
#endif
#line 582
                    g_ctfWaitingPlayerFlag = 0;
                }
                break;
            case 2:
            case 3:
                break;
            }
            if ((Player_CheckTeamPointWin(round) != 0) && (g_gameSettings.counters.elapsed == 0)) {
                Playerai_EndRound(round);
            }
        }
    }
}

/* The round settings and counters, read through fresh getters so each block rebuilds the address. */
static inline Shared_Game *currentGame(void) {
    return &g_gameSettings;
}
static inline CGameStatus *gameStatus(void) {
    return &g_gameSettings.counters;
}
/* Returns 1 when a team (team rounds) or a player has reached the score limit. With a controller
   mode set, humanWon records whether the human team or a human player got there; in mode 1 a
   computer winner does not end the round. */
s32 Player_CheckScoreLimit(Round *round) {
    Shared_Game *game;
    ActorNode *player;
    u32 team, i;
    u32 slot;
    u8 mode;
    if (Cinema_IsSequenceActive() || Cinema_IsSequenceInWindow()
        || (gameStatus()->mode == 0 && (gameStatus()->teams || !UI_Options_FragTagBug()))
    ) {
        return 0;
    }
    if (gameStatus()->mode != 0) RUNNER_SCORE_WIN(gameStatus()->humanWon);
    if (gameStatus()->teams != 0) {
#if defined(VERSION_US)
        if (gameStatus()->mode == 0) {
            return 0;
        }
#endif
        team = 0xFF;
        game = currentGame();
        if (game->controllerMode != 0) {
            slot = 0;
            while (game->slots[slot].enabled == 0) {
                slot++;
            }
            team = g_gameSettings.slots[slot].team;
        }
        for (i = 0; (s32)i < 5; i++) {
            if (gameStatus()->mode <= gameStatus()->scores[i]) {
                mode = currentGame()->controllerMode;
                if (mode == 0) {
                    return 1;
                }
                if (i == team) {
                    gameStatus()->humanWon = 1;
                    return 1;
                }
                gameStatus()->humanWon = 0;
                if (mode != 1) {
                    return 1;
                }
            }
        }
    } else {
#if __SIZEOF_POINTER__ > 4
        for (player = GUEST_GET(round->players, ActorNode *); player != 0; player = GUEST_GET(player->next, ActorNode *)) {
#else
#line 653
        for (player = round->players; player != 0; player = player->next) {
#endif
#line 654
#if __SIZEOF_POINTER__ > 4
            if (gameStatus()->mode <= GUEST_GET(player->scores, struct SubActor *)->score) {
#else
#line 654
            if (gameStatus()->mode <= player->scores->score) {
#endif
#line 655
                mode = currentGame()->controllerMode;
                if (mode != 0) {
                    if (player->kind < 4) {
                        gameStatus()->humanWon = 1;
                        return 1;
                    }
                    gameStatus()->humanWon = 0;
                    if (mode == 1) {
                        continue;
                    }
                }
                return 1;
            }
        }
    }
    return 0;
}

/* 80225D10_5.CPP */
/* Checks accumulated opponent scores and updates the completion flag. */

extern int Player_GetPlayerIndex(Root *,FragTagPlayerListNode *);

/* Reports whether a team's points reached the point target (none when it is 0); in a trial it records
   in humanWon whether that team is the human side's and, when it is not, keeps looking. */

/* Ends a match when its conditions are met, unless a menu or pause is up (Cinema_IsSequenceActive,
   Cinema_IsSequenceInWindow), the match is locked at 0x1C of the rules g_matchRoundCounters or the game g_matchEndingTeamWheelClose disallows
   it at 0xCC9: outside a cutscene (Menu_CountLiveNodes_PlayerUpdatefragtagselection) the time limit at 0x14 of the rules counts down by
   the frame time while Playerai_CountActivePlayers says the clock runs and ends the match when it expires (clearing
   humanWon at 0xA8 of the rules in trial kind 3); outside a cutscene a score limit reached through Player_CheckScoreLimit
   ends it while the rules' limit at 0x18 is set and 0x54 is clear; and when g_selectedProfileHealthOptionEnabled asks, it counts
   the active players among the first eight and how many of them are out, ending the match once all
   are out, directly or, when a mode 14 player takes part, only after the rules' round count at 0x9C
   reaches 3, marking humanWon. */

extern s32 Menu_CountLiveNodes(struct CMenu_t **);

extern s32 Playerai_CountActivePlayers(PlayerWorldActorTables *);

static inline SharedPlayer *player_at(PlayerWorldActorTables *world, u32 index) {
    SharedPlayer *player;
    s32 count;

    player = 0;
    count = 0;
    if (index < 8U) {
#if __SIZEOF_POINTER__ > 4
        player = GUEST_GET(world->players, SharedPlayer *);
#else
#line 702
        player = world->players;
#endif
#line 703
        if (player != 0) {
            do {
                if (count == (s32) index) {
                    return player;
                }
#if __SIZEOF_POINTER__ > 4
                player = GUEST_GET(player->views16E0.view16E0_2.next, SharedPlayer *);
#else
#line 708
                player = player->views16E0.view16E0_2.next;
#endif
#line 709
                count += 1;
            } while (player != 0);
        }
    }
    return player;
}

extern unsigned char g_gameplayRoundState[];
#define g_gameplayRoundState STORAGE_VIEW(g_gameplayRoundState, s32)

extern void *SoundVoicePool_GetGlobalState(void);

extern s32 SoundVoicePool_StopNode(void *, void *);

extern void Gobjinst_UpdateActorController(void *base);

extern void Gobjinst_UpdateActorRootDisplacement(char *);

extern void GameObject_DrawBlobShadow(void *actor, CVector3 *offset, s32 raised);

extern void Cache_UnlockResource(void *cache, void *resource);

/* Draws the per-player overlays for one view between Geometry_BeginModelBatch and Geometry_FlushModelBatch: for each player
   in the list from 0x20 it draws the scope model 0xC84 or 0xC85 (by the zoom mode at 0x120C) at the
   player's view matrix while zoomed in at 0x11FC, the player's display through Weaponai_DrawRedMarkerQuad when it
   belongs to this view and is enabled at 0x1210, and in team games (0x24 or 0x78 of g_matchRoundCounters) a
   teammate marker through Playerai_DrawAimMarker for every other player on the viewing player's team. */

extern void *Gsky_FindScreenMessage(void *);

extern s32 Scene_FindModelIdIndex(struct Shared_World *, s32);

extern int Scene_GetIndexedModelResource(char *, s32);

extern void Geometry_QueueDirectModel(int, void *, char *, s32, s32);

extern void Playerai_DrawAimMarker(void *);

extern s32 g_gameLoopFrameCount;

#undef g_playerWeaponClassMode
extern unsigned char g_playerWeaponClassMode[];
#define g_playerWeaponClassMode STORAGE_VIEW(g_playerWeaponClassMode, s32)

s32 Player_CheckTotalScoreWin(Root *root) {
    GameRules *initial=g_gameSession.match.rules; GameRules *state;
 FragTagPlayerListNode *node; int i,sum,skip; unsigned char *settings;
 if(initial->totalScoreTarget==0) return 0;
#if __SIZEOF_POINTER__ > 4
 node=GUEST_GET(root->players, FragTagPlayerListNode *); state=initial;
#else
#line 754
 node=root->players; state=initial;
#endif
#line 755
 if(node) { settings=(unsigned char *)state - ((ptrdiff_t)offsetof(Shared_Game, counters)); }
#if __SIZEOF_POINTER__ > 4
 for(;node;node=GUEST_GET(node->next, FragTagPlayerListNode *)) {
#else
#line 756
 for(;node;node=node->next) {
#endif
#line 757
  skip=Player_GetPlayerIndex(root,node);
  sum=0;
  for(i=0;i<8;i++) {
   if(i!=skip) {
#if __SIZEOF_POINTER__ > 4
    sum+=GUEST_GET(node->scores, struct Scores *)->score[i];
#else
#line 761
    sum+=node->scores->score[i];
#endif
#line 762
    if(sum>=state->totalScoreTarget) {
     { unsigned char trialKind=settings[13]; if(trialKind) {
      if(node->playerIndex<4) {state->humanWon=1;return 1;}
      state->humanWon=0;
      if(trialKind==1) continue;
     }
     } return 1;
    }
   }
  }
 }
 return 0;
}

s32 Player_CheckTeamPointWin(struct World *world) {
    GameRules *target;
    GameRules *rules;
    Settings580 *settings;
    Settings580 *trial;
    s32 humanTeam;
    s32 i;
    s32 team;
    s32 kind;

    target = g_gameSession.match.rules;
    if (target->pointTarget == 0) {
        return 0;
    }
    i = 0;
    settings = &g_gameSession.match.settings;
    humanTeam = 0xFF;
    if (settings->trialKind != 0) {
        for (; settings->roster[i].active == 0; i++) {
        }
        humanTeam = g_gameSession.match.settings.roster[i].team;
    }
    for (team = 0; team < 5; team++) {
        rules = g_gameSession.match.rules;
        if (rules->teamPoints[team] >= rules->pointTarget) {
            if (team == humanTeam) {
                rules->humanWon = 1;
                return 1;
            }
            trial = &g_gameSession.match.settings;
            kind = trial->trialKind;
            rules->humanWon = 0;
            if (kind == 0) {
                return 1;
            }
        }
    }
    return 0;
}

void Playerai_UpdateRoundLimits(PlayerWorldActorTables *world) {
    SharedPlayer *player;
    GameRules *rules;
    GameSessionState *game;
    GameRules *limits;
    s32 i;
    s32 active;
    s32 out;
    s32 special;

    if (Cinema_IsSequenceActive() == 0 && Cinema_IsSequenceInWindow() == 0) {
        rules = g_gameSession.match.rules; RUNNER_ROUND_CLOCK(rules->timeLimit);
        if (rules->locked != 0 || g_gameSession.match.settings.allowed == 0) {
            return;
        }
        if (Menu_CountLiveNodes(&g_gameSession.match.messages.head) == 0 && rules->timeLimit > 0.0f && g_gameSession.clockPaused == 0) {
            if (Playerai_CountActivePlayers(world) != 0) {
                rules->timeLimit -= g_frameElapsedTime;
            }
            if (rules->timeLimit <= 0.0f && rules->locked == 0) {
                rules->timeLimit = 0.0f;
                if (g_gameSession.match.settings.trialKind == 3) {
                    rules->humanWon = 0;
                }
                Playerai_EndRound(world);
            }
        }
        game = &g_gameSession.match;
        /* Boss trials have no score limit. Their win is an elimination. */
        if (rules->scoreLimit == 0 && rules->locked == 0 && g_gameSession.clockPaused == 0 &&
            Menu_CountLiveNodes(&game->messages.head) == 0 && Runner_TakeRoundEnd(RUNNER_END_WIN)) {
            rules->humanWon = 1;
            Playerai_EndRound(world);
            return;
        }
        if (Menu_CountLiveNodes(&game->messages.head) == 0 && Player_CheckScoreLimit(world) != 0) {
            limits = game->rules;
            if (limits->locked == 0 && g_gameSession.clockPaused == 0 && limits->scoreLimit > 0 && limits->sudden == 0) {
                Playerai_EndRound(world);
            }
        }
        if (g_gameSettings.counters.enabled != 0) {
            active = 0;
            out = 0;
            special = 0;
            for (i = 0; i < 8; i++) {
                player = player_at(world, i);
#if __SIZEOF_POINTER__ > 4
                if (player != 0 && GUEST_GET(player->views5D8.view5D8_1.record, struct Record *)->display != 0) {
#else
#line 856
                if (player != 0 && player->views5D8.view5D8_1.record->display != 0) {
#endif
#line 857
                    active++;
                    if (player->views5E4.view5E4_3.alive == 0) {
                        out++;
                    }
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET(player->views5D8.view5D8_1.record, struct Record *)->characterId == 14) {
#else
#line 861
                    if (player->views5D8.view5D8_1.record->characterId == 14) {
#endif
#line 862
                        special = 1;
                    }
                }
            }
            if (out == active) {
                if (special) {
                    limits = g_gameSession.match.rules;
                    if (limits->rounds >= 3) {
                        limits->humanWon = 1;
                        Playerai_EndRound(world);
                    }
                } else {
                    g_gameSettings.counters.humanWon = 1;
                    Playerai_EndRound(world);
                }
            }
        }
    }
}

void Playerai_StopInactivePlayerSounds(char *game) {
    char *actor;

    if (g_gameplayRoundState == 11 || g_gameplayRoundState == 8) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    actor = GUEST_GET(((GamePlayerListView *)(game))->players, char *);
#else
#line 888
    actor = ((GamePlayerListView *)(game))->players;
#endif
#line 889
    while (actor != 0) {
        if (Cinema_IsSequenceInWindow() != 0 || ((ObjRecV5 *)(actor))->voiceActive == 0) {
            void *work;

            work = SoundVoicePool_GetGlobalState();
#if __SIZEOF_POINTER__ > 4
            SoundVoicePool_StopNode(work, GUEST_GET(((ObjRecV5 *)(actor))->firstResourceHandle.v0, void *));
#else
#line 894
            SoundVoicePool_StopNode(work, ((ObjRecV5 *)(actor))->firstResourceHandle.v0);
#endif
#line 895
            ((ObjRecV5 *)(actor))->firstResourceHandle.v1 = 0;
            work = SoundVoicePool_GetGlobalState();
#if __SIZEOF_POINTER__ > 4
            SoundVoicePool_StopNode(work, GUEST_GET(((ObjRecV5 *)(actor))->secondResourceHandle.v0, void *));
#else
#line 897
            SoundVoicePool_StopNode(work, ((ObjRecV5 *)(actor))->secondResourceHandle.v0);
#endif
#line 898
            ((ObjRecV5 *)(actor))->secondResourceHandle.v1 = 0;
        } else if (g_frontendScreenStatus.status[7] == 0) {
#if __SIZEOF_POINTER__ > 4
            void *owner = GUEST_GET(((ObjRecV5 *)(actor))->view, void *);
#else
#line 900
            void *owner = ((ObjRecV5 *)(actor))->view;
#endif
#line 901
            s32 blocked;

            if (owner == 0) {
                blocked = 0;
            } else {
                blocked = ((View *)(owner))->shieldActive != 0;
            }
            if (blocked == 0) {
                Block *base;
                s32 old_value;
                s32 new_value;
                f32 saved_value;

                base = &((ObjRecV5 *)(actor))->actorBlock;
                old_value = ((FragTagSelectionActorView *)actor)->value86C;
                saved_value = g_frameElapsedTime;
                ((FragTagSelectionActorView *)actor)->flags |= 0x200;
                base->value = 16;
                base->flags = (s32)((u32)base->flags & 0xFFFDFFFFu);
                Gobjinst_UpdateActorController(base);
                if (((ObjRecV5 *)(actor))->cooldown <= 0.0f) {
                    Gobjinst_UpdateActorRootDisplacement((char *)base);
                }
                new_value = ((ObjRecV5 *)(actor))->controllerState;
                g_frameElapsedTime = saved_value;
                if (old_value != new_value) {
                    ((ObjRecV5 *)(actor))->stateChangeClear = 0;
                }
                ((ObjRecV6 *)(actor))->savedPosition = ((ObjRecV5 *)(actor))->currentPosition;
                ((ObjRecV6 *)(actor))->savedYaw = ((ObjRecV5 *)(actor))->yaw;
                ((ObjRecV6 *)(actor))->savedSourceHandle = ((ObjRecV5 *)(actor))->sourceHandle;
                ((ObjRecV6 *)(actor))->savedResourceBlock = ((ObjRecV5 *)(actor))->resourceBlock;
                ((ObjRecV6 *)(actor))->savedFlags &= ~0x200;
            }
        }
#if __SIZEOF_POINTER__ > 4
        actor = GUEST_GET(((ObjRecV5 *)(actor))->next, char *);
#else
#line 936
        actor = ((ObjRecV5 *)(actor))->next;
#endif
#line 937
    }
}

void Playerai_UpdateViewModelBounds(void *game, void *view) {
    void *node;

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(((WorldPlayerHeadView *)(game))->players, void *);
#else
#line 943
    node = ((WorldPlayerHeadView *)(game))->players;
#endif
#line 944
    if (node != 0) {
        do {
            void *owner;

#if __SIZEOF_POINTER__ > 4
            owner = GUEST_GET(((FragTagLinkedActorView *)(node))->owner, void *);
#else
#line 948
            owner = ((FragTagLinkedActorView *)(node))->owner;
#endif
#line 949
            if (owner != 0) {
                if (owner == view) {
                    void *actor;

                    actor = &((FragTagLinkedActorView *)(node))->actorBlock;
                    if (((PlayerViewModeView *)(owner))->viewMode == 0) {
                        if (((CachedPlayerModelView *)(actor))->renderFlags & 0x40000) {
                            void *resource;

                            resource = Cache_RequestResource(
                                0, ((CachedPlayerModelView *)(actor))->resourceKey,
                                ((CachedPlayerModelView *)(actor))->resourceKey,
                                ((CachedPlayerModelView *)(actor))->resourceFlags,
                                4, 0, 0, g_playerModelResourceTag, 1);
                            if (resource != 0) {
                                void *linked;
                                void *linkedOwner;

#if __SIZEOF_POINTER__ > 4
                                linked = GUEST_GET(((CachedPlayerModelView *)(actor))->player, void *);
#else
#line 967
                                linked = ((CachedPlayerModelView *)(actor))->player;
#endif
#line 968
#if __SIZEOF_POINTER__ > 4
                                Gobjinst_UpdateModelBounds(actor, GUEST_WORD(s32, SetN64_GetPackSection(GUEST_GET(*(N64cGuestPtr *)resource, void *), 0)));
#else
#line 968
                                Gobjinst_UpdateModelBounds(actor, (s32)SetN64_GetPackSection(*(void **)resource, 0));
#endif
#line 969
#if __SIZEOF_POINTER__ > 4
                                linkedOwner = GUEST_GET(((LinkedActorOwnerView *)(linked))->owner, void *);
#else
#line 969
                                linkedOwner = ((LinkedActorOwnerView *)(linked))->owner;
#endif
#line 970
                                if (linkedOwner != 0) {
                                    CVector3 delta;

                                    delta.x = ((ViewPositionXView *)(linkedOwner))->positionX -
                                              ((CachedPlayerModelView *)(actor))->positionX;
                                    delta.y = 0.0f;
#if __SIZEOF_POINTER__ > 4
                                    delta.z = (GUEST_GET((((LinkedActorOwnerView *)(linked))->owner), ViewPositionZView *))->positionZ -
#else
#line 976
                                    delta.z = ((ViewPositionZView *)(((LinkedActorOwnerView *)(linked))->owner))->positionZ -
#endif
#line 977
                                              ((CachedPlayerModelView *)(actor))->positionZ;
                                    GameObject_DrawBlobShadow(actor, &delta, 1);
                                }
#if __SIZEOF_POINTER__ > 4
                                Cache_UnlockResource(0, resource);
#else
#line 980
                                Cache_UnlockResource(0, GUEST_PTR(resource, void *));
#endif
#line 981
                            }
                        }
                    } else {
                        goto generic;
                    }
                } else if (owner != 0) {
generic:
                    if (((FragTagLinkedActorView *)(node))->flags & 0x40000) {
                        void *resource;

                        resource = Cache_RequestResource(
                            0, ((FragTagLinkedActorView *)(node))->resourceKey,
                            ((FragTagLinkedActorView *)(node))->resourceKey,
                            ((FragTagLinkedActorView *)(node))->resourceFlags,
                            4, 0, 0, g_playerModelResourceTag, 1);
                        if (resource != 0) {
#if __SIZEOF_POINTER__ > 4
                            Gobjinst_UpdateModelBounds(node, GUEST_WORD(s32, SetN64_GetPackSection(GUEST_GET(*(N64cGuestPtr *)resource, void *), 0)));
                            Cache_UnlockResource(0, resource);
#else
#line 997
                            Gobjinst_UpdateModelBounds(node, (s32)SetN64_GetPackSection(*(void **)resource, 0));
                            Cache_UnlockResource(0, GUEST_PTR(resource, void *));
#endif
#line 999
                        }
                    }
                }
            }
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(((FragTagLinkedActorView *)(node))->next, void *);
#else
#line 1003
            node = ((FragTagLinkedActorView *)(node))->next;
#endif
#line 1004
        } while (node != 0);
    }
}

void Playerai_DrawPlayerModelsForView(GamePlayerListView *game, void *view) {
    char *player;
    GameRules *match;
    s32 team;
    s32 zoomed;
    s32 model;

    match = g_gameSession.match.rules;
    team = -1;
    if (match->teams != 0 || match->teamRule != 0) {
#if __SIZEOF_POINTER__ > 4
        team = (GUEST_GET(((struct PlayerSettingsOwnerView *) Gsky_FindScreenMessage(view))->settings, struct Record *))->team;
#else
#line 1018
        team = ((struct Record *) ((struct PlayerSettingsOwnerView *) Gsky_FindScreenMessage(view))->settings)->team;
#endif
#line 1019
    }
    Geometry_BeginModelBatch();
#if __SIZEOF_POINTER__ > 4
    for (player = GUEST_GET(game->players, char *); player != 0; player = GUEST_GET(((FragTagPlayerListView *)(player))->nextPlayer, char *)) {
#else
#line 1021
    for (player = game->players; player != 0; player = ((FragTagPlayerListView *)(player))->nextPlayer) {
#endif
#line 1022
        zoomed = 0;
        if (((FragTagPlayerListView *)(player))->zoomLevel > 0.0f) {
            zoomed = 1;
        }
        if (zoomed) {
            if (((FragTagPlayerListView *)(player))->zoomModelVariant != 0) {
                model = Scene_FindModelIdIndex(&g_world, 3204);
            } else {
                model = Scene_FindModelIdIndex(&g_world, 3205);
            }
            if (model != -1) {
                Geometry_QueueDirectModel(Scene_GetIndexedModelResource(&g_world, model), (char *)&((Shared_ActorView *)player)->transform1600, &g_defaultParticleLighting, 0, -1);
            }
        }
        if (((FragTagPlayerListView *)(player))->weaponHandle != 0 && ((FragTagPlayerListView *)(player))->alternateFireState != 0 && ((FragTagPlayerListView *)(player))->weaponHandle == GUEST_WORD(unsigned int, view)) {
            Weaponai_DrawRedMarkerQuad((char *)&((SharedPlayer *)player)->views1C.view2E8_27.weapon, (char *)&((SharedPlayer *)player)->views1C.view458_29.ammo);
        }
        if ((g_gameSession.match.rules->teams != 0 || g_gameSession.match.rules->teamRule != 0)
#if __SIZEOF_POINTER__ > 4
            && (GUEST_GET(((FragTagPlayerListView *) player)->profile, struct Record *))->team == team && Gsky_FindScreenMessage(view) != player) {
#else
#line 1040
            && ((struct Record *) ((FragTagPlayerListView *) player)->profile)->team == team && Gsky_FindScreenMessage(view) != player) {
#endif
#line 1041
            Playerai_DrawAimMarker(player);
        }
    }
    Geometry_FlushModelBatch();
}

extern CGameStatus g_matchRoundCounters; /* the session clock and round counters (RENDERCOUNTERS.H) */

void Player_DrawMatchCountdown(void *unusedPlayer, ViewState *viewState) {
    f32 x;
    f32 y;
    f32 center_x;
    f32 center_y;
    f32 scale_x;
    f32 scale_y;
    f32 position;

    if (Cinema_IsSequenceActive() != 0) {
        return;
    }
    if (Cinema_IsSequenceInWindow() != 0) {
        return;
    }
    /* The countdown is the round time at 0x14 of g_matchRoundCounters (0x801468B4), which the original addresses
       from g_playerHudSpriteMode's page. */
    if (g_matchRoundCounters.timeLimit <= 0.0f) {
        return;
    }

    position = g_matchRoundCounters.timeLimit * g_playerMatchCountdownTimeScale;
    x = (f32)(s32)(position * g_playerMatchCountdownDigitScales[0]);
    scale_x = viewState->width / (f32)g_hudReferenceViewportWidth;
    position -= x * g_playerMatchCountdownDigitScales[1];
    scale_y = viewState->height / (f32)g_hudReferenceViewportHeight;
    if ((x < g_playerMatchCountdownDigitLimit) && (position < g_playerMatchCountdownFractionLimit) &&
        ((g_gameLoopFrameCount % 15U) < 5U)) {
        return;
    }

    if (g_playerWeaponClassMode == 1) {
        if (g_frontendCurrentVideoModeIndex == 0) {
            center_x = (f32)g_hudReferenceViewportWidth * g_playerMatchCountdownCenterXScale;
            scale_x *= g_playerMatchCountdownSpriteScale;
            center_y = g_playerMatchCountdownStandardPosition[0];
            scale_y *= g_playerMatchCountdownSpriteScale;
        } else {
            center_y = g_playerMatchCountdownAlternatePosition[0];
            center_x = (f32)g_hudReferenceViewportWidth * g_playerMatchCountdownStandardPosition[1];
        }
    } else {
        center_x = (f32)g_hudReferenceViewportWidth * g_playerMatchCountdownAlternatePosition[1];
        center_y = (f32)(g_hudReferenceViewportHeight - 10) * g_playerMatchCountdownAlternatePosition[1];
    }

    OnScreen_DrawSpriteNumber((s32)x, center_x - (scale_x * g_playerMatchCountdownDigitOffsets[0]),
                   center_y, scale_x, scale_y, 1, 1, 0, (0xffffff00u | (u8)(g_playerHudSpriteMode)));
    OnScreen_DrawSpriteNumber((s32)position, center_x + (2.0f * scale_x),
                   center_y, scale_x, scale_y, 1, 0, 2, (0xffffff00u | (u8)(g_playerHudSpriteMode)));
    OnScreen_SetupTextRendering();
    Onscrn_DrawText(&g_playerMatchCountdownText,
                  (s32)(center_x - (scale_x * g_playerMatchCountdownDigitOffsets[1])),
                  (s32)(center_y - (scale_y * g_playerMatchCountdownSpriteOffsets[0])),
                  0xFF, 0, 0, scale_x, scale_y);
}

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
extern void BuildDirectionMatrix(Matrix *, CVector3 *);
extern void TranslateMatrix(Matrix *, f32 x, f32 y, f32 z);
extern void SwapMatrixUpForward(Matrix *);
extern void Graphu64_ConvertMatrixToFixed(Matrix *src, void *dst);
static inline void buildForceMarkerTransform(Shared_ActorView *player, s32 attract, CVector3 *normal) {
    Matrix matrix;
    CVector3 offset;
    BuildDirectionMatrix(&matrix, normal);
    Graphu64_ScaleVector(&offset, normal, 5.12f);
    Graphu64_AddVec3(&offset, &offset, &player->targetPosition);
    TranslateMatrix(&matrix, offset.x, offset.y, offset.z);
    SwapMatrixUpForward(&matrix);
    Graphu64_ConvertMatrixToFixed(&matrix, player->transform1600);
}
extern const float g_forceMarkerDurationEuropean;
void Playerai_ToggleForceMarkerEuropean(Shared_ActorView *player, s32 attract) {
    void *screen;
    if (player->aimTarget != 0) {
        if (player->marker.time > 0.0f) {
            player->marker.time = 0;
            SoundElement_PlayFlatSound(1400);
            screen = player->message;
            if (screen == 0) return;
            Camera_PostScreenMessage((void *)&g_frontendScreenStatus, screen, (u8 *)g_forceMarkerRemovedTextEuropean[g_frontendScreenStatus.settings.language]);
        } else {
            player->targetPosition = player->aimPoint;
            player->attract = attract;
            player->marker.time = g_forceMarkerDurationEuropean;
            buildForceMarkerTransform(player, attract, &player->aimNormal);
            SoundElement_PlayFlatSound(1400);
            screen = player->message;
            if (screen == 0) return;
            if (attract != 0) Camera_PostScreenMessage((void *)&g_frontendScreenStatus, screen, (u8 *)g_forceMarkerAttractTextEuropean[g_frontendScreenStatus.settings.language]);
            else Camera_PostScreenMessage((void *)&g_frontendScreenStatus, screen, (u8 *)g_forceMarkerRepulseTextEuropean[g_frontendScreenStatus.settings.language]);
        }
    }
}
#endif

/* 80225D10_6.CPP */
static inline s32 playerHasForce(ForcePlayer *player, f32 zero) { s32 value = 0; if (zero < player->strength) value = 1; return value; }
void Playerai_ApplyPlayerForces(void *listObject, void *bodyObject) {
    ForcePlayerList *list = listObject;
    ForceBody *body = bodyObject;
    ForcePlayer *player;
    s32 changed;
    CVector3 delta, direction;
    f32 distance, force, dot;
    f32 one, zero;
#if __SIZEOF_POINTER__ > 4
    player = GUEST_GET(list->head, ForcePlayer *);
#else
#line 1159
    player = list->head;
#endif
#line 1160
    changed = 0;
    if (player != 0) {
        zero = 0.0f;
        one = g_playerForceMarkerUnit;
    do {
        if (player->active != 0 && playerHasForce(player, zero)) {
            Graphu64_SubtractVectors(&delta, &player->origin, &body->position);
            distance = (delta.x * delta.x + delta.y * delta.y) + delta.z * delta.z;
            Graphu64_NormalizeVec3(&delta);
            changed = 1;
            if (g_playerForceMarkerMaximumDistance < distance) {
                force = g_playerForceMarkerStrength / distance;
                if (g_frameElapsedTime < one) force *= g_frameElapsedTime;
                if (player->attract == 0) force = -force;
                direction = body->velocity;
                Graphu64_NormalizeVec3(&direction);
                dot = delta.x * direction.x + delta.y * direction.y;
                dot += delta.z * direction.z;
                if (dot < zero) dot = -dot;
                dot += one;
                dot *= g_playerForceMarkerProjectionScale;
                force *= dot;
                Graphu64_ScaleVector(&delta, &delta, force);
            }
            Graphu64_AddVec3(&body->velocity, &body->velocity, &delta);
        }
#if __SIZEOF_POINTER__ > 4
        player = GUEST_GET(player->next, ForcePlayer *);
#else
#line 1186
        player = player->next;
#endif
#line 1187
    } while (player != 0);
    }
    if (changed != 0) {
        delta = body->velocity;
        Graphu64_NormalizeVec3(&delta);
        body->direction = delta;
    }
}

/* 800C7C90.CPP */
const float k_PlayerUpdatefragtagselectionEncodedWords[8] = {
    0.5f, 32.0f, 0.5f, 32.0f,
    0.5f, 32.0f, 0.5f, 32.0f,
};

/* 800C7CB0.CPP */
#if defined(RAGE_BOOT_IMAGE_SOURCE)
const char s_playerAnimObjectInfoText[24] = "player anim object info";
#endif
