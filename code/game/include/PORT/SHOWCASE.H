#ifndef PORT_SHOWCASE_H
#define PORT_SHOWCASE_H
/**
 * @module The live showcase controls of the game, all console cvars that hold for one run only.
 *
 * g_introLoop 1 opens every match on its camera track, a demo too, keeps the track running back and forth and ignores
 * every button, until it is 0.
 * g_lightingCycle N switches r_levelDynamicLighting every N seconds of the intro or the match, baked first.
 * g_viewCycle N passes the view of a bot match to the next bot every N seconds. 0 turns a cycle off.
 */
#include <stdint.h>

/** Follows the frame just built: starts the scene clock, switches the lighting and passes the view when due. */
void G_ShowcaseFrame(void);

/** Answers 1 while g_introLoop asks every match, a demo too, to open on its intro. */
int G_ShowcaseIntroAsked(void);

/** Answers 1 while the intro that runs is held by g_introLoop. */
int G_ShowcaseIntroLoop(void);

/**
 * Steps the looped intro track.
 * @param time Track time.
 * @param step Time this frame passes.
 * @param start First time of the camera window.
 * @param end Time the track or its window ends, whichever comes first.
 * @return The next track time.
 */
float G_ShowcaseIntroTime(float time, float step, float start, float end);

/** Counts the view passes, so the camera interpolation sees each one as a cut. */
uint32_t G_ShowcaseViewCut(void);

#endif
