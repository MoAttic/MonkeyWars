/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_CART_CONVERT_H
#define INST_CART_CONVERT_H
/**
 * @module Converts the big endian cartridge world slice into the native pack binaries at import time. Every RNC
 * stream is unpacked, every typed scalar is written little endian, every byte plane leaf has the planes of each field
 * reversed, and every directory that held a packed child is rebuilt with 8 byte aligned sections. The game reads the
 * result with no conversion. Layouts are const tables (inst_cart_layouts.c), never text programs.
 */
#include <stddef.h>
#include <stdint.h>

enum : uint32_t {
    INST_CART_ROOT_GROUPS = 24u,
    INST_CART_LEVEL_GROUP = 5u,
    INST_CART_LEVEL_SECTIONS = 13u,
    INST_CART_ALIGN = 8u,
    INST_CART_MAX_DEPTH = 16u
};

/** Index of a type inside its layout. */
typedef uint16_t InstCartTypeId;

/** A section or slot no type reaches: copied byte identical. */
enum : InstCartTypeId { INST_CART_RAW = 0xFFFFu };

/** The shape of one layout type. */
typedef enum InstCartKind : uint8_t {
    INST_CART_RECORD = 1,       /* fixed fields */
    INST_CART_VARIANT,          /* a tag picks one record, size of the largest */
    INST_CART_SLOTS,            /* count value slots of stride bytes, each picked by a tag in the rest record */
    INST_CART_TAIL,             /* head record, then element records to the end of the extent */
    INST_CART_COUNTED,          /* head record, then count element records */
    INST_CART_CHAIN,            /* head record, then count blocks: block record plus raw payload */
    INST_CART_PACKED,           /* an RNC1 or RNC2 stream of the inner type, stored unpacked */
    INST_CART_LEAF,             /* u32 stride, u32 count, count records */
    INST_CART_PLANES,           /* u32 stride, u32 count, stride byte planes of count bytes */
    INST_CART_DIRECTORY,        /* u32 n, n offsets, u32 end: section i typed by sections[i], raw past the list */
    INST_CART_DIRECTORY_EACH,   /* a directory whose sections are all the inner type */
    INST_CART_DIRECTORY_TAGGED  /* a directory whose sections are records picked by their tag */
} InstCartKind;

/** The target of one reference field. */
typedef struct InstCartRef {
    uint8_t section;           /* section of the nearest enclosing directory the offset counts from */
    InstCartTypeId target;     /* type of the referenced bytes */
} InstCartRef;

/** A fixed record. */
typedef struct InstCartRecord {
    const char *widths;        /* one char per field: '1', '2', '4', '8' a scalar, 'r' a u32 reference. Spaces ignored */
    const InstCartRef *refs;   /* one per 'r', in field order, nullptr when none */
    uint8_t ref_count;
} InstCartRecord;

/** One tag value and the type it picks. */
typedef struct InstCartCase {
    uint32_t tag;
    InstCartTypeId type;
} InstCartCase;

/** Where a tag sits and what it picks. */
typedef struct InstCartSelect {
    uint16_t offset;           /* byte offset of the tag in the record */
    uint8_t width;             /* 1, 2 or 4, big endian in the cartridge */
    uint16_t step;             /* SLOTS only: the tag of slot i is at offset + i * step */
    const InstCartCase *cases;
    uint16_t case_count;
} InstCartSelect;

/** One scalar of a count expression. */
typedef struct InstCartTerm {
    uint16_t offset;
    uint8_t width;             /* 1, 2 or 4 */
} InstCartTerm;

/** floor(multiply * product(terms) / divide) over unsigned big endian fields of a record, checked for overflow. */
typedef struct InstCartExpr {
    InstCartTerm terms[2];
    uint8_t term_count;        /* 1 or 2 */
    uint32_t multiply, divide;
} InstCartExpr;

/** One type of a layout. */
typedef struct InstCartType {
    const char *name;
    InstCartKind kind;
    union {
        InstCartRecord record;                                                       /* RECORD */
        InstCartSelect select;                                                       /* VARIANT, DIRECTORY_TAGGED */
        struct { uint16_t count, stride; InstCartTypeId rest; InstCartSelect select; } slots;     /* SLOTS */
        struct { InstCartTypeId head, element; } tail;                               /* TAIL */
        struct { InstCartTypeId head, element; InstCartExpr count; } counted;        /* COUNTED */
        struct { InstCartTypeId head, block; InstCartExpr count, payload; } chain;   /* CHAIN */
        InstCartTypeId inner;                                    /* PACKED, LEAF, PLANES, DIRECTORY_EACH */
        struct { const InstCartTypeId *sections; uint16_t count; } directory;        /* DIRECTORY */
    };
} InstCartType;

/** A layout: its types and the root. */
typedef struct InstCartLayout {
    const char *name;
    const InstCartType *types;
    uint16_t type_count;
    InstCartTypeId root;
} InstCartLayout;

/** A growable byte buffer the converter fills. */
typedef struct InstCartBuffer {
    uint8_t *bytes;
    size_t size, capacity;
} InstCartBuffer;

/** What one conversion or verification touched. */
typedef struct InstCartCensus {
    size_t streams;            /* RNC streams unpacked */
    size_t rebuilt;            /* directories rebuilt with new offsets */
    size_t directories;        /* directories converted in place */
    size_t records;            /* records converted */
    size_t plane_leaves;       /* plane leaves whose field planes were reversed */
    size_t references;         /* non null references followed */
    size_t swapped_bytes;      /* bytes inside a scalar of width 2 or more */
    size_t raw_bytes;          /* bytes no type reaches, kept unchanged */
    size_t padding_bytes;      /* zero bytes added to align rebuilt sections */
} InstCartCensus;

/** The converted world: one native file per root group, empty for retired groups 20 and 22. */
typedef struct InstCartWorld {
    InstCartBuffer group[INST_CART_ROOT_GROUPS];
    InstCartCensus census;
} InstCartWorld;

/* Layout tables and the world map (inst_cart_layouts.c). */

/**
 * Gives the layout of a root group.
 * @param group The group, 0 to INST_CART_ROOT_GROUPS - 1.
 * @return The layout, nullptr for retired groups 20 and 22 and for an index past the table.
 */
const InstCartLayout *inst_cart_root_layout(uint32_t group);

/**
 * Gives the level arena layout, whose root is the 13 section level directory.
 * @return The layout.
 */
const InstCartLayout *inst_cart_level_layout(void);

/**
 * Gives the type of one level section inside the level layout, as stored (a packed section gives its inner type).
 * @param section The section, 0 to INST_CART_LEVEL_SECTIONS - 1.
 * @return The type, INST_CART_RAW for section 8 and for an index past the table.
 */
InstCartTypeId inst_cart_level_section_type(uint32_t section);

/**
 * Converts the whole world slice: reads its 24 group root directory and converts each live group by its layout.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param out Receives the groups. Freed with inst_cart_world_free, also after a failure.
 * @return 0 on success, -1 with errno set (EINVAL, ENOMEM, EILSEQ for bytes that do not fit a layout).
 */
[[nodiscard]] int inst_cart_world_convert(const uint8_t *world, size_t size, InstCartWorld *out);

/**
 * Frees a converted world.
 * @param world The world, may be nullptr.
 */
void inst_cart_world_free(InstCartWorld *world);

/* Engine (inst_cart_convert.c). */

/**
 * Checks a layout: every type id in range, record widths valid, references only inside in place subtrees, no
 * reference in a plane record, selectors and expressions name whole scalar fields, no nesting deeper than
 * INST_CART_MAX_DEPTH.
 * @param layout The layout.
 * @return 0 when it holds, -1 with errno EINVAL and inst_cart_error() naming the first fault.
 */
[[nodiscard]] int inst_cart_layout_check(const InstCartLayout *layout);

/**
 * Gives the fixed size of a type.
 * @param layout The layout.
 * @param type The type.
 * @return The size in bytes for RECORD, VARIANT (largest) and SLOTS, 0 for a type whose size depends on its bytes.
 */
size_t inst_cart_type_size(const InstCartLayout *layout, InstCartTypeId type);

/**
 * Converts cartridge bytes of one type into native bytes.
 * @param layout The layout.
 * @param type The type of the whole input, usually layout->root.
 * @param cart The cartridge bytes, big endian.
 * @param size Their length, the extent of the type.
 * @param out Receives the native bytes, appended to an empty buffer.
 * @param census Receives the counts, added to, may be nullptr.
 * @return 0 on success, -1 with errno set (EINVAL, ENOMEM, EOVERFLOW, EILSEQ) and inst_cart_error() set.
 */
[[nodiscard]] int inst_cart_convert(const InstCartLayout *layout, InstCartTypeId type, const uint8_t *cart, size_t size,
                                    InstCartBuffer *out, InstCartCensus *census);

/**
 * Checks native bytes against a type: little endian directories with in range, non decreasing offsets and an end
 * equal to the extent, 8 byte aligned sections where the type reaches a packed node, leaf and plane headers that fit,
 * no RNC magic where a packed node sits.
 * @param layout The layout.
 * @param type The stored type (a packed node is checked as its inner type).
 * @param native The native bytes.
 * @param size Their length.
 * @param census Receives the counts, added to, may be nullptr.
 * @return 0 when they hold, -1 with errno EILSEQ and inst_cart_error() set.
 */
[[nodiscard]] int inst_cart_verify(const InstCartLayout *layout, InstCartTypeId type, const uint8_t *native,
                                   size_t size, InstCartCensus *census);

/**
 * Gives one section of a native directory.
 * @param native The directory bytes, little endian.
 * @param size Their length.
 * @param index The section.
 * @param bytes Receives the section start.
 * @param length Receives the section length.
 * @return 0 on success, -1 with errno EILSEQ for a directory or index that does not fit.
 */
[[nodiscard]] int inst_cart_section(const uint8_t *native, size_t size, uint32_t index, const uint8_t **bytes,
                                    size_t *length);

/**
 * Counts the sections of a native directory.
 * @param native The directory bytes, little endian.
 * @param size Their length.
 * @return The count, 0 for bytes that are no directory.
 */
size_t inst_cart_section_count(const uint8_t *native, size_t size);

/**
 * Counts RNC1 and RNC2 magics ("RNC" then byte 1 or 2) at any byte position.
 * @param bytes The bytes.
 * @param size Their length.
 * @return The count.
 */
size_t inst_cart_rnc_magic_count(const uint8_t *bytes, size_t size);

/**
 * Frees a buffer's bytes and empties it.
 * @param buffer The buffer, may be nullptr.
 */
void inst_cart_buffer_free(InstCartBuffer *buffer);

/**
 * Describes the last failure on this thread.
 * @return The text, "" when none. Never nullptr.
 */
const char *inst_cart_error(void);
#endif
