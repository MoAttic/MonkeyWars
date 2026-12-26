/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The timing of a showcase: a level intro or a bot match that switches the level lighting and passes the one view
 * from bot to bot on its own. Every time is counted in built game frames, so the same run switches on the same frames on
 * any host. Nothing here reads a clock, a cvar or the game.
 */
#ifndef COM_SHOWCASE_H
#define COM_SHOWCASE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** What the frame just built shows. */
typedef enum Com_ShowcaseScene {
    COM_SHOWCASE_NONE,  /* anything else, which holds no clock */
    COM_SHOWCASE_INTRO, /* the camera track before a match */
    COM_SHOWCASE_PLAY   /* a match in play */
} Com_ShowcaseScene;

/** The clock of the scene that runs. Zeroed is no scene. */
typedef struct Com_Showcase {
    Com_ShowcaseScene scene;
    uint32_t frame; /* built frames since the scene began, 0 on its first */
} Com_Showcase;

/** What the frame just built asks for. */
typedef struct Com_ShowcaseStep {
    bool started;  /* the first frame of a scene */
    int lighting;  /* the level lighting to show, 0 baked or 1 dynamic, or -1 to leave it alone */
    bool pass_view; /* the view goes to the next bot */
} Com_ShowcaseStep;

/**
 * Counts one built frame and answers what it asks for.
 * @param clock The showcase clock.
 * @param scene What the frame shows. A change of scene starts the clock again.
 * @param lighting_seconds Seconds each lighting stays, baked first, or 0 to leave the lighting alone.
 * @param view_seconds Seconds the view stays with one bot in play, or 0 to leave it alone.
 * @param frames_per_second Built frames in one second of play.
 * @return The actions of this frame.
 */
Com_ShowcaseStep Com_ShowcaseAdvance(Com_Showcase *clock, Com_ShowcaseScene scene, int lighting_seconds,
                                     int view_seconds, uint32_t frames_per_second);

/**
 * Gives the opacity of the title of a looped intro: full for three seconds, then down to nothing over half a second.
 * @param clock The showcase clock. Before the intro starts its clock the title is full.
 * @param frames_per_second Built frames in one second of play, 2 or more.
 * @return The opacity, 0 to 255.
 */
int Com_ShowcaseTitleAlpha(const Com_Showcase *clock, uint32_t frames_per_second);

/**
 * Says whether a bots only demo has run its time. A length asked for in seconds decides alone. Without one, a demo that
 * passes its view from bot to bot runs until someone leaves it, and any other demo ends at its usual time.
 * @param time Session time the demo has run.
 * @param usual_end Session time the demo ends at when nothing is asked for.
 * @param demo_seconds Seconds the demo lasts, or 0 when no length is asked for.
 * @param view_seconds Seconds the view stays with one bot, or 0 when the view never passes.
 * @param time_per_second Session time that passes in one second.
 * @return true once the demo is over.
 */
bool Com_ShowcaseDemoEnds(float time, float usual_end, int demo_seconds, int view_seconds, float time_per_second);

/**
 * Picks the seat after another in rising order, wrapping at the last.
 * @param seats One bit for every seat that can hold the view.
 * @param current The seat that holds it, 0 to 31.
 * @return The next seat, current itself when it is the only one, or -1 with no seat.
 */
int Com_ShowcaseNextSeat(uint32_t seats, int current);

/**
 * Steps a track time back and forth between two ends, so a looped camera never jumps. A time short of the lower end runs
 * forward to it.
 * @param time Track time.
 * @param step Time one frame passes, above 0.
 * @param low Lower end.
 * @param high Upper end, above low.
 * @param direction 1 forward or -1 backward, turned at an end.
 * @return The next time.
 */
float Com_ShowcaseBounce(float time, float step, float low, float high, int *direction);

#ifdef __cplusplus
}
#endif

#endif
