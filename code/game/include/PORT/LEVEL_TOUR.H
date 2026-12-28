#ifndef PORT_LEVEL_TOUR_H
#define PORT_LEVEL_TOUR_H
/**
 * @module The intro of a pack arena, which flies its camera_tour.json before the match. A cartridge level flies a camera
 * track in the match itself.
 */
#include "COMMON/GAME_SESSION.H"
#include "TYPES.H"

/**
 * Picks the mode a match starts with.
 * @param key The scene key of the level.
 * @return The intro mode, or the match mode for a pack arena without a tour.
 */
s32 G_LevelIntroMode(s32 key);

/**
 * Sets up the intro of a pack arena: its level loads by its scene key and the one player only holds the view. The
 * player takes no input, so no button opens a menu and nothing but the tour moves the camera.
 * @param session The session entering the intro.
 * @return False when the session holds no pack arena with a tour, and nothing was done.
 */
bool G_LevelTourReset(GameSession *session);

/**
 * Ends the tour after one pass, or on the click or the confirm that ends the camera track of a cartridge level. A stick or
 * any other button ends neither. The session fades to black and starts the match, and the camera flies on until the
 * picture is gone.
 * @param session The session in the intro.
 * @return False when no tour runs, and the cartridge input rules apply.
 */
bool G_LevelTourInput(GameSession *session);

/** Moves the view to where the tour is, before the world is drawn. The clock waits while the level loads. */
void G_LevelTourFrame(void);

/**
 * Tells whether the tour of a pack arena is on screen.
 * @param seconds Receives the place of its camera, in seconds from its start. Null takes nothing.
 * @return True while it flies. False while its level loads, and in every other mode.
 */
bool G_LevelTourFlies(float *seconds);

#endif
