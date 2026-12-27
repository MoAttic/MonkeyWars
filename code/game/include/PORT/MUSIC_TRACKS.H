#ifndef PORT_MUSIC_TRACKS_H
#define PORT_MUSIC_TRACKS_H
/* The game's own ids of the frontend music tracks: the argument of G_MusicPlay and S_MusicTrack, the track ids of
   data/audio/cues.json. */
enum {
    MUSIC_TRACK_TITLE = 16,        /* the title and intro backdrop */
    MUSIC_TRACK_MENU = 52,         /* the main menu, the options and the character select */
    MUSIC_TRACK_RESULTS_FIRST = 56, /* the post match results: one of four, drawn at random */
    MUSIC_TRACK_RESULTS_COUNT = 4,
    MUSIC_TRACK_RETALIATION = 61   /* a Frag Tag retaliation, until the tag comes back */
};
#endif
