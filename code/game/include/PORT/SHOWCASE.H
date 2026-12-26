#ifndef PORT_SHOWCASE_H
#define PORT_SHOWCASE_H
/**
 * @module The live showcase controls of the game, all console cvars that hold for one run only.
 *
 * g_introLoop 1 flies the level's camera before every match, a demo too, keeps the track running back and forth and
 * ignores every button that would skip it, until it is 0. While it holds, no player is drawn and the level title fades
 * away after its first seconds.
 * g_lightingCycle N switches r_levelDynamicLighting every N seconds of the intro or the match, baked first.
 * g_viewCycle N passes the view of a bot match to the next bot every N seconds. 0 turns a cycle off.
 * g_demoSeconds N ends a bots only demo after N seconds. At 0 a demo with a g_viewCycle runs until a button ends it, and
 * any other demo ends after its usual 45 seconds.
 */
#include <stdint.h>

/** Follows the frame just built: starts the scene clock, switches the lighting and passes the view when due. */
void G_ShowcaseFrame(void);

/** Answers 1 while g_introLoop asks every match, a demo too, to fly its level camera. */
int G_ShowcaseIntroAsked(void);

/** Answers 1 while a camera track of the match in play is held by g_introLoop. */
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

/** Gives the opacity of the level title, 0 to 255: full unless a looped intro has shown it long enough. */
int G_ShowcaseTitleAlpha(void);

/** Counts the view passes, so the camera interpolation sees each one as a cut. */
uint32_t G_ShowcaseViewCut(void);

#endif
