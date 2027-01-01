#ifndef PORT_MUSIC_TRACKS_H
#define PORT_MUSIC_TRACKS_H
/* The game's own ids of its music tracks: the argument of G_MusicPlay and S_MusicTrack, the track ids of
   data/audio/cues.json. The song bank also holds 50, 60 and 65, which no mode of the cartridge plays. */
enum {
    MUSIC_TRACK_VICTORY = 50,     /* Player Victory: a boss of The Netherscape is down. It plays once */
    MUSIC_TRACK_MENU = 52,        /* the main menu, the options, the character select and the results */
    MUSIC_TRACK_ARENA_FIRST = 56, /* a match on an arena without music of its own: one of four, drawn at random */
    MUSIC_TRACK_ARENA_COUNT = 4,
    MUSIC_TRACK_RETALIATION = 61  /* a Frag Tag retaliation, until the tag comes back */
};
#endif
