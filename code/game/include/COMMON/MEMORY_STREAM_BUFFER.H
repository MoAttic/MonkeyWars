#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_MEMORY_STREAM_BUFFER_H
#define COMMON_MEMORY_STREAM_BUFFER_H
#include "TYPES.H"

/* Memory stream buffer, byte cursor, size, open state, and ready flag. */


struct MemoryStreamBuffer;
typedef struct MemoryStreamBuffer MemoryStreamBuffer;


struct MemoryStreamBuffer {
    void *data;
#line 14
    s32 cursor;
    s32 size;
    s32 opened;
    s32 ready;
};
extern MemoryStreamBuffer g_stdioResourceStream;


extern int g_stdioFormattedLength;



extern s32 (*g_stdioArgumentWriteCallback)(s32 *, s32, s32);


extern s32 (*g_stdioScratchCallback)(s32 *);



extern int (*g_stdioWriteCallback)(void);




extern int g_stdioResourceOpenCount;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
