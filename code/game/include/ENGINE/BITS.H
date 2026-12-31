#ifndef ENGINE_BITS_H
#define ENGINE_BITS_H

/* Bit tests and updates of flag words, done unsigned whatever the type of the field. */
#define BITS_OF(value, mask) ((u32)(value) & (u32)(mask))
#define BITS_HAS(value, mask) (BITS_OF(value, mask) != 0U)
#define BITS_SET(field, mask) ((field) = (__typeof__(field))((u32)(field) | (u32)(mask)))
#define BITS_CLEAR(field, mask) ((field) = (__typeof__(field))((u32)(field) & ~(u32)(mask)))

#endif
