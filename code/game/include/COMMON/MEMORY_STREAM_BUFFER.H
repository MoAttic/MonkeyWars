#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_MEMORY_STREAM_BUFFER_H
#define COMMON_MEMORY_STREAM_BUFFER_H
#include "TYPES.H"

/* Memory stream buffer, byte cursor, size, open state, and ready flag. */


struct MemoryStreamBuffer;
typedef struct MemoryStreamBuffer MemoryStreamBuffer;


struct MemoryStreamBuffer {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr data;
#else
#line 13
    u8 *data;
#endif
#line 14
    s32 cursor;
    s32 size;
    s32 opened;
    s32 ready;
};
extern MemoryStreamBuffer g_stdioResourceStream;


extern int g_stdioFormattedLength;



extern int g_stdioArgumentWriteCallback;


extern int g_stdioScratchCallback;



extern int g_stdioWriteCallback;




extern int g_stdioResourceOpenCount;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_MEMORY_STREAM_BUFFER_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_MEMORY_STREAM_BUFFER_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
