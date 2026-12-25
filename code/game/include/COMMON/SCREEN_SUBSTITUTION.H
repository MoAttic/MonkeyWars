#ifndef SCREEN_SUBSTITUTION_H
#define SCREEN_SUBSTITUTION_H

#include "TYPES.H"

#ifdef VERSION_US_REV1
typedef char ScreenMessageSubstitutionSource[4];

static inline int ScreenMessage_UsesSubstitution(const void *text, const ScreenMessageSubstitutionSource *source)
{
    const unsigned char *bytes = (const unsigned char *)*source;
    /* The US Rev 1 linker alias overlays the start of a cinema text string. */
    u32 value = ((u32)bytes[0] << 24U) | ((u32)bytes[1] << 16U) |
                     ((u32)bytes[2] << 8U) | (u32)bytes[3];
    return text == (const void *)(unsigned long)value;
}
#else
typedef u8 *ScreenMessageSubstitutionSource;

static inline int ScreenMessage_UsesSubstitution(const void *text, const ScreenMessageSubstitutionSource *source)
{
    return text == *source;
}
#endif

#endif
