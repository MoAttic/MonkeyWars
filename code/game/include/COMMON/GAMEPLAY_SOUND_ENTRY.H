#ifndef COMMON_GAMEPLAY_SOUND_ENTRY_H
#define COMMON_GAMEPLAY_SOUND_ENTRY_H
/* One gameplay sound table entry: a native pointer to the slot holding the message text pointer, and a dialog hook. */
typedef struct GameplaySoundEntry { void *sound; int hook; } GameplaySoundEntry;
/* Entry 0 holds the screen message text slot, entry 1 is the null terminator the original table ends with. */
#define GAMEPLAY_SOUND_TABLE_COUNT 2
#endif
