#ifndef COMMON_ENTRYRECAT0V3_H
#define COMMON_ENTRYRECAT0V3_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"

struct SceneFrameItemReference;
struct SceneFrameItemReference {
    char data[32];
};


struct PakDirectoryEntryKindView;
typedef struct PakDirectoryEntryKindView PakDirectoryEntryKindView;




struct NoteState;
struct NoteState {
    u32 file_size;
    u32 game_code;
    u16 company_code;
    char ext_name[4];
    char game_name[16];
    char pad[2];
};



#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pakCompanyCodeFixed;
#else
#line 31
extern unsigned char * g_pakCompanyCodeFixed;
#endif





struct SceneFrameItemReference;

struct PakDirectory;
typedef struct PakDirectory PakDirectory;

struct Device;
typedef struct Device Device;

struct PakDirectoryEntryKindView;

struct Device;

struct NoteState;
typedef struct NoteState NoteState;

struct PakDirectory;






extern void Note_FreeScratchBuffer(void);

void Note_AllocateScratchBuffer(void);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_ENTRYRECAT0V3_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_ENTRYRECAT0V3_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
