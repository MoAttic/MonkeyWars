#ifndef RENDER_RECORD_OUTPUT_AND_TIMED_SESSION_VIEWS_H
#define RENDER_RECORD_OUTPUT_AND_TIMED_SESSION_VIEWS_H
#include "TYPES.H"
struct RecordOutputFieldsView {
    char pad0[0x8];
    float thirdScalar;
    char pad8[0xC - 0x8 - sizeof(float)];
    float fourthScalar;
    char padC[0x10 - 0xC - sizeof(float)];
    float secondScalar;
    char pad10[0x20 - 0x10 - sizeof(float)];
    int outputWord;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
