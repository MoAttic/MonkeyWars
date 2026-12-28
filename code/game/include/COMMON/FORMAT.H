#ifndef COMMON_FORMAT_H
#define COMMON_FORMAT_H
#include "TYPES.H"


struct Format;
struct Format {
    s32 word0;
    s32 flags;
    s32 type;
    s32 bits;
    s32 word4;
    u32 mask[4];
    s32 shift[4];
};

struct Format;


struct Format;
typedef struct Format Format;


struct Config;
struct Config {
    unsigned char type;
    unsigned char flags;
    short last;
    short x;
    short y;
    short a;
    short b;
    int d;
    int e;
    int f;
    int g;
};

#if defined(__has_include)
#endif
#endif
