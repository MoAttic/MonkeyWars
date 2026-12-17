#ifndef PORT_MUSIC_TRACKS_H
#define PORT_MUSIC_TRACKS_H
/* The game's own ids of the frontend music tracks: the argument of SoundElement_SetMusicPlaybackEnabled. The game
   names them with these ids on every cartridge, and the port's mod aliases (title, menu, results) are keyed on the same
   ids, so the two cannot drift apart. */
enum {
    MUSIC_TRACK_TITLE = 16,        /* the title and intro backdrop */
    MUSIC_TRACK_MENU = 52,         /* the main menu, the options and the character select */
    MUSIC_TRACK_RESULTS_FIRST = 56, /* the post match results: one of four, drawn at random */
    MUSIC_TRACK_RESULTS_COUNT = 4
};
#endif
