#include "PORT/GAME_FAIL.H"
#include <stdio.h>
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "include_asm.h"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "COMMON/VIDEO_DIMENSIONS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "RENDER/UPDATEFADETRANSITION.H"
#include "COMMON/HOST_LIBC.H"
#include "COMMON/FIXED_STEP.H"
#include "PORT/GAME_LOOP.H"
#include "PORT/RUNNER_MATCH.H"

extern void DrawColorRectangle(void *unused, s8 *color, s32 left, s32 top,
                          s32 right, s32 bottom);


#include "COMMON/GAME_SESSION.H"


void DrawSessionFade(struct GameSession *session) {
    s8 color[4];
    f32 value;
    s32 alpha;

    color[0] = 0;
    color[1] = 0;
    color[2] = 0;
    value = session->timer;
    alpha = 0xFF;
    if (!(value < 0)) {
        alpha = 0;
        if (!(1.0f < value)) {
            alpha = 0xFF;
            if (value >= 0.0f) {
                alpha = -1 - (s32)(value * g_sessionFadeAlphaScale);
            }
        }
    }
    color[3] = (s8)alpha;
    DrawColorRectangle(session, color, 0, 0, SCREEN_WD, SCREEN_HT);
}

/* Compares two byte strings lexicographically, returning -1 for either null pointer. */
int CompareByteStrings(u8 *a, u8 *b) {
 if (!a || !b) return -1;
 while (*a && *b) {
  if (*a < *b) return -1;
  if (*a > *b) return 1;
  a++; b++;
 }
 if (*a) return 1;
 if (*b) return -1;
 return 0;
}

u8 *CopyString(u8 *destination, u8 *source)
{
  u8 *readCursor;
  u8 *writeCursor;
  u8 firstByte;
  u8 copiedByte;
 do { firstByte = *source; readCursor = source + 1; } while (0);
  *destination = firstByte;
  writeCursor = destination - -1;
  if (firstByte != 0)
  {
    do
    {
      copiedByte = *readCursor;
      readCursor += 1;
      *writeCursor = copiedByte;
      writeCursor += 1;
    }
    while (copiedByte != 0);
  }
  return destination;
}

int IsModeThirteen(void) {
    return g_gameSession.mode == 13;
}

/** Tells the scenario runner whether a match is in play: the round session runs as mode 13 and resumes as mode 14. */
int Runner_MatchInPlay(void) {
    return g_gameSession.mode == 13 || g_gameSession.mode == 14;
}

/** Tells the scenario runner the level id of the match in play, whoever started it, or -1 with no match. */
int Runner_LevelInPlay(void) {
    return Runner_MatchInPlay() ? g_selectedLevelId : -1;
}

/** Tells the scenario runner how many bots the player settings seat. */
int Runner_BotsSeated(void) {
    int bots = 0;
    for (size_t i = 0; i < sizeof g_gameSettings.playerSettings / sizeof g_gameSettings.playerSettings[0]; i++) {
        bots += g_gameSettings.playerSettings[i].enabled == 1 && g_gameSettings.playerSettings[i].locked != 0;
    }
    return bots;
}

/**
 * Writes the build version text shown on the debug overlay.
 */
void Game_FormatVersion(void) {
    if (snprintf(g_buildVersionTextBuffer, sizeof(g_buildVersionTextBuffer), "%s %s", g_buildDateTimeTextRev1,
                 g_buildVersionSuffix) < 0) {
        G_Fatal("the build version text cannot be written");
    }
}

/** Reset three large-offset fields and mark the record active. */
void BeginSessionFadeIn(void *gameSession) {
    struct GameSession *session = gameSession;
    session->phase = 1;
    session->timer = 0;
    session->fastFade = 0;
}

/* Steps the session's screen fade by the frame time g_frameElapsedTime (fastFade picks the fast rate). Phase 2 fades out: the
 * timer falls to zero, then keeps counting below it until -4 before the session switches to mode 0x14 and fades back
 * in. Phase 1 fades in, at least one built frame of the rate per call, until the timer reaches one. */
void UpdateFadeTransition(GameSession *session) {
    f32 step;
    f32 rate;
    f32 timer;
    f32 next;

    if (session->phase == 0) {
        return;
    }
    step = 0.1f;
    if (session->fastFade != 0) {
        step = 0.5f;
    }
    rate = step;
    switch (session->phase) {
    case 2:
        timer = session->timer;
        if (timer > 0.0f) {
            step = g_frameElapsedTime;
            next = timer - rate * step;
            session->timer = next;
            if (next < 0.0f) {
                session->timer = 0.0f;
            }
        } else {
            session->timer = timer - Game_StepScale(g_frameElapsedTime);
        }
        if (session->timer < -4.0f) {
            s32 saved = session->mode;
            session->mode = 20;
            session->timer = 0.0f;
            session->phase = 1;
            session->previousMode = saved;
        }
        break;
    case 1:
        timer = session->timer;
        if (g_frameElapsedTime < g_sessionFrameMinimumFadeStep) {
            next = timer + step * g_sessionFrameMinimumFadeStep;
        } else {
            next = timer + step * g_frameElapsedTime;
        }
        session->timer = next;
        if (next >= 1.0f) {
            session->phase = 0;
            session->timer = 1.0f;
            session->fastFade = 0;
        }
        break;
    default:
        break;
    }
}
