#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_NAME_H
#define COMMON_NAME_H
#include "TYPES.H"
#include "COMMON/ENTRYRECAT6C.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MENU_ABBDC_VERSIONS.H"

struct Name;
struct Name {
    u8 flags[2];
    u8 code[20];
    u8 text[0x46 - 0x16];
};

struct PakDisplayName;
typedef struct PakDisplayName PakDisplayName;

struct PakDisplayName;
struct PakDisplayName {
    char text[60];
    char code[70 - 0x3C];
};

struct Name;
typedef struct Name Name;

/* One pak note line of the note list: its label, the note name and its size text. */
typedef struct PakNoteText {
    char label[40];
    char name[20];
    char size[10];
} PakNoteText;


/* One pak transfer link: a player's record slot picked as a copy source and its state. */
typedef struct PakMenuLink {
    s32 player;
    s32 entry;
    s32 state;
} PakMenuLink;
/* The 0x648-byte save packet: four profile records, the chosen profile and a CRC over the records. */
typedef struct PakSavePacket {
    Profile saved[4];
    s32 savedProfile; /* 0x640 */
    u32 checksum; /* 0x644 */
} PakSavePacket;
/* The pak and name-entry menu block (Scene memory) g_pakProfileScreenState points to. */

struct Char;
struct Char {
    char c;
    char pad;
};

struct Char;





extern void *g_pakProfileGameNames[];
















struct Blk;
typedef struct Blk Blk;










struct Blk;
struct Blk {
    char p0[4];
    s32 reservedWord4;
    char p1[36];
    s32 animationClock;
    char p2[40];
    s32 panelState;
    char p3[2772];
    s32 selectedNote;
    s32 noteScrollOffset;
    void *noteLabel;
#line 228
    char p4[100];
    s32 nameEntryPhase;
    s32 nameEntryTimer;
};





struct Triple;

#if defined(__has_include)
#endif
#endif
