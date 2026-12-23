#ifndef MENU_PAK_DIRECTORY_VIEWS_H
#define MENU_PAK_DIRECTORY_VIEWS_H
#include "TYPES.H"
#include "COMMON/ENTRYRECAT0V3.H"
struct PakDirectoryEntryKindView {
    char pad[0x11];
    unsigned char kind;
    unsigned char subtype;
};
/* One entry of the controller pak directory read from the pak bytes: 17 + 2 = 19 bytes. */
_Static_assert(sizeof(struct PakDirectoryEntryKindView) == 19, "pak directory entry record");
struct PakDirectory {
    s32 free;
    NoteState notes[16];
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
