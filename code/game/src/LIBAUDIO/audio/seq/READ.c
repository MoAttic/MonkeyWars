#include "LIBAUDIO/libaudio.h"

/* READ.CPP */
/* read8_Read.c */
/** Consume and return one byte from the stream pointer at offset 8. */
int read8(struct ALSeq_s *stream) {
#if __SIZEOF_POINTER__ > 4
    unsigned char *cursor = GUEST_GET(stream->curPtr, unsigned char *);
#else
#line 7
    unsigned char *cursor = stream->curPtr;
#endif
#line 8
    int value = *cursor;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(stream->curPtr, cursor + 1);
#else
#line 9
    stream->curPtr = cursor + 1;
#endif
#line 10
    return value;
}

/** Consume and return two big-endian bytes from the stream pointer at offset 8. */
s16 read16(ALSeq *sequenceObject) {
    struct ALSeq_s *stream = sequenceObject;
    unsigned char *p;
    u32 b0;
    u32 b1;

#if __SIZEOF_POINTER__ > 4
    p = GUEST_GET(stream->curPtr, unsigned char *);
#else
#line 20
    p = stream->curPtr;
#endif
#line 21
    b0 = p[0];
    p = p + 1;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(stream->curPtr, p);
#else
#line 23
    stream->curPtr = p;
#endif
#line 24
    b1 = p[0];
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(stream->curPtr, p + 1);
#else
#line 25
    stream->curPtr = p + 1;
#endif
#line 26
    return (s16)((b0 << 8) | b1);
}

s32 read32(ALSeq *sequenceObject) {
    struct ALSeq_s *stream = sequenceObject;
    unsigned char *p;
    unsigned int b0, b1, b2, b3;

#if __SIZEOF_POINTER__ > 4
    p = GUEST_GET(stream->curPtr, unsigned char *);
#else
#line 34
    p = stream->curPtr;
#endif
#line 35
    b0 = p[0];
    p = p + 1;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(stream->curPtr, p);
#else
#line 37
    stream->curPtr = p;
#endif
#line 38
    b1 = p[0];
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(stream->curPtr, p + 1);
#else
#line 39
    stream->curPtr = p + 1;
#endif
#line 40
    b2 = p[1];
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(stream->curPtr, p + 2);
#else
#line 41
    stream->curPtr = p + 2;
#endif
#line 42
    b3 = p[2];
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(stream->curPtr, p + 3);
#else
#line 43
    stream->curPtr = p + 3;
#endif
#line 44
    return (b0 << 24) | (b1 << 16) | (b2 << 8) | b3;
}

/* 802B243C_2.CPP */
