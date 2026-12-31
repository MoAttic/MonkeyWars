/* SPDX-License-Identifier: GPL-3.0-or-later */
/* How the menus come, go and sound, in one place.
 *
 * A screen type (ui_screen_type.h) names the animation a screen comes in with, the one it goes out with and the sound of
 * each. This file holds what it names: the sounds, the animations and the run that plays them, and the sweeps to black.
 *
 * Every time is in seconds. An animation is a list of keys measured on the original console game: a pose is reached when the
 * original first shows it, the first one with the sound. The pose is read off the line between two keys at the exact time asked
 * for, so a motion looks the same at every render rate. The game steps a run by
 * the length of its tick. A render stands menu_lag seconds before the newest step and reads the pose of that time.
 *
 * Pure C: no audio, no clock and no renderer. */
#ifndef MENU_TRANSITION_H
#define MENU_TRANSITION_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- sounds ------------------------------------------------------------------------------------------------------ */

/* The sounds of the menus, each by its cue in data/audio/cues.json. They are those of the cartridge's own menu code. The
 * cartridge asks for 1120 at its slider and has no sample for it, so it is heard only with a pack that brings one. */
typedef enum MenuSound {
    MENU_SOUND_NONE = 0,
    MENU_SOUND_LEVEL = 1120,   /* a volume of the effects turns */
    MENU_SOUND_TICK = 3700,    /* a row of a list loses the cursor, or a team is chosen */
    MENU_SOUND_STATIC = 3701,  /* a dip of static on a standing pane, or on steel that has just landed */
    MENU_SOUND_CLOSE = 3702,   /* a pane of glass folds */
    MENU_SOUND_OPEN = 3703,    /* a pane of glass unfolds */
    MENU_SOUND_SLIDE = 3704,   /* the steel panels start to slide, in or out */
    MENU_SOUND_LAND = 3705,    /* the thud: a fighter or its weapons are locked in, or the steel of a page that locks nothing in lands */
    MENU_SOUND_ITEM = 3707,    /* the cursor of a rack moves or its item turns */
    MENU_SOUND_STRAP = 3708,   /* the strap of a console is pressed, a skin is chosen, or a row may not act yet */
    MENU_SOUND_PLACE = 3709,   /* the cursor goes to another arena or trial, or the level of a bot is chosen */
    MENU_SOUND_MEDAL = 3710,   /* the cursor goes to another medal, or a character is taken */
    MENU_SOUND_FIGHTER = 3711, /* the cursor goes to another fighter */
    MENU_SOUND_TURN = 3713,    /* the value of a row turns, or a scrolling grid shifts */
    MENU_SOUND_WHOOSH = 3715   /* the picture sweeps to black */
} MenuSound;

/* As many as there are sounds, so a list never runs out of room. */
enum { MENU_SOUNDS_MOST = 14 };

/* What a step of the menus sounds, in order, each sound once. */
typedef struct {
    MenuSound sound[MENU_SOUNDS_MOST];
    int count;
} MenuSounds;

/* Adds a sound that is not in the list yet. Silence adds nothing. */
void menu_sounds_add(MenuSounds *sounds, MenuSound sound);

/* ---- animations -------------------------------------------------------------------------------------------------- */

typedef struct {
    float x, y;
} MenuScale;

/* The edges of a pane of glass as fractions of its rect at rest: 0, 0, 1, 1 is the rest rect. */
typedef struct {
    float x0, y0, x1, y1;
} MenuGlass;

/* What a render draws of a screen: the scale of its rows about the centre of the picture, the glass of its panels, and how far
 * its steel doors are in, 0 past the sides of the picture and 1 shut. */
typedef struct {
    MenuScale rows;
    MenuGlass glass;
    float doors;
} MenuPose;

/* A pose and the time it stands at. */
typedef struct {
    double seconds;
    MenuPose pose;
} MenuKey;

/* What an animation moves. */
typedef enum {
    MENU_FRAME_GLASS = 0, /* a pane that folds */
    MENU_FRAME_STEEL,     /* steel panels that slide in from the sides */
    MENU_FRAME_STILL      /* nothing: the screen is there or gone at once */
} MenuFrame;

/* The original leaves the backdrop bare this long between two panes. */
#define MENU_BARE_SECONDS (4.0 / 60.0)

/* One way a screen comes or goes. */
typedef struct MenuAnim {
    MenuFrame frame;
    const MenuKey *keys; /* the first at 0 seconds, the last at the end. nullptr for a screen that stands at once */
    int key_count;
    /* What follows matters only to an animation a screen comes in with. */
    double wait;    /* the bare backdrop between the end of the screen before and the start of this one */
    bool band;      /* a faint yellow band rises through the glass while it stands */
    float band_foot; /* where the band starts, in percent of the picture height above the foot of the pane */
} MenuAnim;

extern const MenuAnim MENU_ANIM_SPRING_IN; /* glass and rows grow past their size and settle */
extern const MenuAnim MENU_ANIM_CALM_IN;   /* the rows spring, the glass stops at its size */
extern const MenuAnim MENU_ANIM_FOLD_OUT;  /* glass and rows fold flat, then shut */
extern const MenuAnim MENU_ANIM_MAIN_IN;   /* the main menu, whose glass has its own measured rect */
extern const MenuAnim MENU_ANIM_MAIN_OUT;
extern const MenuAnim MENU_ANIM_DOORS_IN; /* the steel panels slide in and land */
extern const MenuAnim MENU_ANIM_DOORS_OUT;
extern const MenuAnim MENU_ANIM_STILL; /* there and gone at once, both ways */

/* How long an animation takes. */
double menu_anim_seconds(const MenuAnim *anim);

/* The pose of an animation at a time. A time before the start holds the first key and one past the end the last. The pose
 * of a still animation is the one at rest. */
MenuPose menu_anim_pose(const MenuAnim *anim, double seconds);

/* The steel doors move this share of the 4:3 picture's width, each to its side. */
#define MENU_DOOR_TRAVEL (0.287f)

/* The pictures of a page that wait for its doors: from the doors shut to the pictures whole. */
#define MENU_LATE_SECONDS (22.0 / 60.0)

/* How far those pictures are in, 0 to 1, at a time after the doors shut. */
float menu_late_share(double seconds);

/* The glass of an empty bay clears over this long once its arena has a picture. */
#define MENU_ARENA_SECONDS (16.0 / 60.0)

/* The rising band of a pane, as a CRT refresh. Lengths are percent of the picture height. It is added after the scanlines. Its
 * speed and size are measured. That it starts again once it has left the top of the pane is a choice, no pane of the
 * original rests long enough to show the period. */
#define MENU_BAND_SPEED (5.55)  /* rise in one second */
#define MENU_BAND_EDGE (1.0f)   /* the soft edge on each side */
#define MENU_BAND_HEIGHT (8.3f) /* between the half strength points */

/* How far the upper half strength point of the band stands above the foot of a resting pane after a time. */
float menu_band_rise(const MenuAnim *in, float pane_height, double seconds);

/* The strength of the band, 0 to 1, at a depth below its upper half strength point. */
float menu_band_strength(float depth);

/* ---- the run of a screen ----------------------------------------------------------------------------------------- */

/* What a step, an input and a request answer. The input raises MOVE_SOUND when the focus moves to another id, and one of the
 * row bits when a row turns, the strap is pressed or a row refuses. The screen type says what each of them sounds. */
enum {
    MWUI_EVENT_OPEN_SOUND = 1,
    MWUI_EVENT_CLOSE_SOUND = 2,
    MWUI_EVENT_OPENED = 4,
    MWUI_EVENT_CLOSED = 8,
    MWUI_EVENT_MOVE_SOUND = 16,
    MWUI_EVENT_STATIC_SOUND = 32,
    MWUI_EVENT_TURN = 64,
    MWUI_EVENT_STRAP = 128,
    MWUI_EVENT_LEVEL = 256,
    MWUI_EVENT_REFUSE = 512,
    MWUI_EVENT_CHOICE = 1024, /* a fighter or its weapons are locked in, with the flash of its window */
    MWUI_EVENT_SHIFT = 2048,  /* a scrolling grid shifts (grid_shift.h), the same cue on every page */
    /* A step on the way to a fighter who is ready. Each has a light cue of its own, and none is the thud. */
    MWUI_EVENT_FIGHTER = 4096, /* its character is taken */
    MWUI_EVENT_SKILL = 8192,   /* its level turns or is taken */
    MWUI_EVENT_SKIN = 16384,   /* its skin turns or is taken */
    MWUI_EVENT_TEAM = 32768,   /* its team turns or is taken */
    MWUI_EVENT_SLIDE = 65536,  /* a drawer of steel starts to slide over the page */
    MWUI_EVENT_LAND = 131072   /* it comes to its end */
};

typedef enum { MENU_PHASE_CLOSED = 0, MENU_PHASE_ENTER, MENU_PHASE_OPEN, MENU_PHASE_EXIT } MenuPhase;

/* A screen on its way in, standing or on its way out. */
typedef struct {
    const MenuAnim *in, *out;
    MenuPhase phase;
    MenuPhase told;  /* the last phase a step answered for */
    double seconds;  /* since the animation started. It counts on once the animation has ended */
    double from;     /* where the animation started, above 0 for one that turned round mid way */
    unsigned due;    /* the MWUI_EVENT_* sound bit the animation has not answered yet */
    MenuSound sound; /* what that bit sounds */
    bool stepped;    /* a step has moved the animation, so a picture may have shown it */
} MenuRun;

/* A closed screen that comes and goes by two animations. */
void menu_run_init(MenuRun *run, const MenuAnim *in, const MenuAnim *out);

/* Stands a screen open with every picture in, for one that is simply there. It answers no event. */
void menu_run_show(MenuRun *run);

/* Starts a screen in, or out, from where it stands. A turn mid way goes on from the nearest pose of the other animation. False
 * for a screen that is already on that way. A sound the run still owes is answered by menu_run_take_due first. */
bool menu_run_open(MenuRun *run, MenuSound sound);
bool menu_run_close(MenuRun *run, MenuSound sound);

/* The sound bit the run still owes, which it then owes no more. */
unsigned menu_run_take_due(MenuRun *run);

/* Moves the run by a time. Answers the sound bit on the first step of an animation, and MWUI_EVENT_OPENED or MWUI_EVENT_CLOSED on
 * the first step that is past its end. Both are answered as late as the other, so the time between two sounds is the
 * original's at every step length. */
unsigned menu_run_step(MenuRun *run, double seconds);

/* The time since the animation ended, below 0 while it runs. */
double menu_run_after(const MenuRun *run);

/* What a render draws of a run. */
typedef struct {
    MenuPose pose;
    bool visible; /* some of the screen is left */
    bool moving;  /* on its way in or out */
} MenuView;

/* The run as it stood a time before its newest step. */
MenuView menu_run_view(const MenuRun *run, double lag);

/* How far the render drawn now stands behind the newest step of the menus, in seconds. 0 until it is set. A time that is
 * below 0 or not a number counts as 0. */
void menu_lag_set(double seconds);
double menu_lag(void);

/* ---- sweeps to black --------------------------------------------------------------------------------------------- */

/* A sweep darkens evenly through every one of its pictures, none left out, holds the solid black for MENU_SWEEP_HOLD_SECONDS and only then changes the screen.
 * Every sweep sounds MENU_SOUND_WHOOSH. */
typedef enum MenuSweep {
    MENU_SWEEP_MATCH = 0, /* every sweep but the two below: 22 frames of the original to black */
    MENU_SWEEP_TRIALS,    /* a trial start: 36 frames */
    MENU_SWEEP_PAUSE,     /* Pause to Options and back: 20 frames */
    MENU_SWEEP_KINDS
} MenuSweep;

/* What a sweep covers. Each has one sweep at a time. */
typedef enum MenuCover {
    MENU_COVER_MAIN = 0, /* the main menu, left for the title or the desktop */
    MENU_COVER_MATCH,    /* the pages of a match: its start, its pause and the ways out of it */
    MENU_COVER_RESULTS,  /* a finished match that gives way to its results */
    MENU_COVERS
} MenuCover;

/* The sweep picture that is solid black. The pictures before it are 0 to MENU_SWEEP_SOLID - 1. */
enum { MENU_SWEEP_SOLID = 12 };

/* How long every sweep stands solid black before the screen changes. */
#define MENU_SWEEP_HOLD_SECONDS (0.5)

/* The seconds after its start at which a sweep turns solid, and at which the screen changes. */
double menu_sweep_dark_seconds(MenuSweep sweep);
double menu_sweep_seconds(MenuSweep sweep);

/* What a sweep shows: a picture and how far the next one has come over it, 0 to 1. The solid black has no next one. */
typedef struct {
    int picture;
    float next;
} MenuSweepLook;

/* What a sweep shows at a time. A time below 0 holds the first picture and one past the darkening the solid black. */
MenuSweepLook menu_sweep_look(MenuSweep sweep, double seconds);

/* The image key of a sweep picture under MENU_SWEEP_SOLID. */
const char *menu_sweep_key(int picture);

typedef enum {
    MENU_SWEEP_IDLE = 0, /* nothing covers */
    MENU_SWEEP_RUNS,     /* it darkens or holds its black */
    MENU_SWEEP_OVER      /* its time is up and the black stands until the cover is reset */
} MenuSweepStage;

/* Starts a sweep over an idle cover. False for a cover that is not idle. */
bool menu_sweep_start(MenuCover cover, MenuSweep sweep);

/* Moves the sweep of a cover by a time and answers its stage. */
MenuSweepStage menu_sweep_step(MenuCover cover, double seconds);

MenuSweepStage menu_sweep_stage(MenuCover cover);

/* Lifts a cover. */
void menu_sweep_reset(MenuCover cover);

/* Whether a sweep blends each picture into the next, as r_texAnimInterp says. Off until it is set, and then a sweep steps. */
void menu_sweep_blend_set(bool on);

/* What a render draws of a cover now, menu_lag behind its newest step. next is 0 while sweeps do not blend. */
MenuSweepLook menu_sweep_shown(MenuCover cover);

#ifdef __cplusplus
}
#endif

#endif
