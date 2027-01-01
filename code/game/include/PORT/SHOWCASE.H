#ifndef PORT_SHOWCASE_H
#define PORT_SHOWCASE_H
/**
 * @module The live showcase controls of the game, all console cvars that hold for one run only.
 *
 * g_introLoop 1 flies the level's camera before every match, a demo too, keeps the track running back and forth and
 * ignores every button that would skip it, until it is 0. While it holds, no player is drawn and the level title fades
 * away after its first seconds.
 * g_lightingCycle N switches all dynamic light, of the level, the shots and the pickups, every N seconds of the intro or the
 * match, the original first. After each switch, by the cycle, a key or a menu, the match posts ORIGINAL LIGHTING or
 * DYNAMIC LIGHTING as a status line, the way it posts the new cheat line.
 * g_viewCycle N passes the view of a bot match to the next bot every N seconds. 0 turns a cycle off.
 * g_demoSeconds N ends a bots only demo after N seconds. At 0 a demo with a g_viewCycle runs until a button ends it, and
 * any other demo ends after its usual 45 seconds.
 *
 * The console commands view_next, view_prev and view_slot pass the same view by hand, so a key or a pad button can be
 * bound to them.
 */
#include <stddef.h>
#include <stdint.h>

/** Follows the frame just built: starts the scene clock, switches the lighting and passes the view when due. */
void G_ShowcaseFrame(void);

/**
 * Asks for the view of a bot match to go on by some bots. The frame built next passes it, or names the reason it cannot on
 * the console.
 * @param steps Bots to go in slot order, back below 0. Bots another camera follows are left out.
 * @param error Receives the reason of a refusal.
 * @param capacity Size of error.
 * @return 1 when the pass waits for the next frame, 0 with no match in play.
 */
int G_ShowcaseViewStep(int steps, char *error, size_t capacity);

/**
 * Asks for the view of a bot match to go to the bot of one player slot, as G_ShowcaseViewStep does.
 * @param slot The player slot, 0 for the first.
 * @param error Receives the reason of a refusal.
 * @param capacity Size of error.
 * @return 1 when the pass waits for the next frame, 0 with no match in play.
 */
int G_ShowcaseViewSlot(int slot, char *error, size_t capacity);

/**
 * Asks for a match in play to show a number of split screen cameras. Bots gain them in the order they join and the bots
 * whose camera came last lose it first. A person keeps their own. The next tick changes them before it places the
 * cameras.
 * @param count The cameras, from one per person (at least 1) to one per fighter.
 * @param error Receives the reason of a refusal.
 * @param capacity Size of error.
 * @return 1 when the count waits for the next tick, 0 when refused.
 */
int G_ShowcaseViewports(int count, char *error, size_t capacity);

/** Gives the match the camera count asked for, if one waits. The tick calls it before its players step. */
void G_ShowcaseViewportsFollow(void);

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

/** Counts the view passes and camera count changes, so the camera interpolation sees each one as a cut. */
uint32_t G_ShowcaseViewCut(void);

#endif
