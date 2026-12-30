/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cartridge to native converter of inst_cart_convert.h. */
#include "packaging/native/inst_cart_convert.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "packaging/native/inst_sprite.h"

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "the pack binaries are little endian");

enum : unsigned {
    RNC_HEADER = 18u,          /* bytes before the packed data of an RNC stream */
    STREAM_TAIL = 7u,          /* zero bytes that may follow a directory end */
    SCAN_DEPTH = 40u           /* walk recursion, which refs add to the type nesting */
};

enum : uint8_t { CONT = 0xFFu };   /* width map value of the bytes after the first of a scalar */

static thread_local char error_text[512];

/** One byte plane run of a plane leaf, reversed after the walk. */
typedef struct PlaneRun {
    size_t at, count;
    InstCartTypeId record;
} PlaneRun;

/** The directory sections a reference counts from: start has count + 1 entries, the last is the end. */
typedef struct Bases {
    const size_t *start;
    size_t count;
} Bases;

/** The state of one walk over one address space. */
typedef struct Scan {
    const uint8_t *data;
    size_t bytes;
    uint8_t *map;                       /* width of each scalar at its first byte, nullptr when verifying */
    PlaneRun *planes;
    size_t plane_count, plane_capacity;
    uint64_t *seen;                     /* followed reference targets, open addressing, 0 is free */
    size_t seen_count, seen_capacity;
} Scan;

/** One conversion or verification run. */
typedef struct Run {
    const InstCartLayout *layout;
    bool little;                        /* the bytes read are native (verify), else cartridge */
    InstCartCensus *census;
    size_t *size;                       /* fixed size of each type, 0 when it depends on bytes */
    bool *packed;                       /* whether a type reaches a packed node */
    Scan s;
} Run;

static int node_convert(Run *c, InstCartTypeId type, const uint8_t *in, size_t size, InstCartBuffer *out);
static int node_verify(Run *c, InstCartTypeId type, const uint8_t *bytes, size_t size);
static int scan(Run *c, InstCartTypeId type, size_t at, size_t limit, const Bases *bases, unsigned depth);

/** Names a type for a message. */
static const char *type_name(const InstCartLayout *layout, long type)
{
    if (!layout || type < 0 || type >= layout->type_count) return "?";
    return layout->types[type].name ? layout->types[type].name : "?";
}

/** Names a layout for a message. */
static const char *layout_name(const InstCartLayout *layout)
{
    return layout && layout->name ? layout->name : "?";
}

/**
 * Records a failure.
 * @param layout The layout, may be nullptr.
 * @param type The type, may be past the layout.
 * @param at The byte offset in the address space being read.
 * @param code The errno value.
 * @param format The text.
 * @return -1.
 */
[[gnu::format(printf, 5, 0)]] static int vfail(const InstCartLayout *layout, long type, size_t at, int code, const char *format, va_list args)
{
    int used = snprintf(error_text, sizeof error_text, "layout %s, type %s, offset %zu: ", layout_name(layout),
                        type_name(layout, type), at);
    if (used > 0 && (size_t)used < sizeof error_text) vsnprintf(error_text + used, sizeof error_text - (size_t)used, format, args);
    errno = code;
    return -1;
}

[[gnu::format(printf, 5, 6)]] static int fail(const Run *c, InstCartTypeId type, size_t at, int code, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vfail(c->layout, type, at, code, format, args);
    va_end(args);
    return -1;
}

[[gnu::format(printf, 3, 4)]] static int fail_layout(const InstCartLayout *layout, long type, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vfail(layout, type, 0, EINVAL, format, args);
    va_end(args);
    return -1;
}

const char *inst_cart_error(void)
{
    return error_text;
}

void inst_cart_buffer_free(InstCartBuffer *buffer)
{
    if (!buffer) return;
    free(buffer->bytes);
    *buffer = (InstCartBuffer){0};
}

static int no_memory(void)
{
    snprintf(error_text, sizeof error_text, "out of memory");
    errno = ENOMEM;
    return -1;
}

/**
 * Makes room for more bytes at the end of a buffer.
 * @param b The buffer.
 * @param extra The bytes to add.
 * @return 0, or -1 with ENOMEM.
 */
static int buffer_grow(InstCartBuffer *b, size_t extra)
{
    if (extra > SIZE_MAX - b->size) return no_memory();
    const size_t need = b->size + extra;
    if (need <= b->capacity) return 0;
    size_t capacity = b->capacity ? b->capacity : 256;
    while (capacity < need) {
        if (capacity > SIZE_MAX / 2) return no_memory();
        capacity *= 2;
    }
    uint8_t *grown = realloc(b->bytes, capacity);
    if (!grown) return no_memory();
    b->bytes = grown;
    b->capacity = capacity;
    return 0;
}

static int buffer_append(InstCartBuffer *b, const uint8_t *bytes, size_t size)
{
    if (!size) return 0;
    if (buffer_grow(b, size)) return -1;
    memcpy(b->bytes + b->size, bytes, size);
    b->size += size;
    return 0;
}

static int buffer_zero(InstCartBuffer *b, size_t size)
{
    if (!size) return 0;
    if (buffer_grow(b, size)) return -1;
    memset(b->bytes + b->size, 0, size);
    b->size += size;
    return 0;
}

static size_t align8(size_t value)
{
    return (value + (INST_CART_ALIGN - 1u)) & ~(size_t)(INST_CART_ALIGN - 1u);
}

static void put_le32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16);
    p[3] = (uint8_t)(value >> 24);
}

static uint32_t get_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint32_t get_be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/** Reads a scalar of width 1, 2 or 4 in the byte order of the run. */
static uint32_t rd(const Run *c, const uint8_t *p, unsigned width)
{
    uint32_t value = 0;
    if (c->little)
        for (unsigned i = width; i-- > 0;) value = value << 8 | p[i];
    else
        for (unsigned i = 0; i < width; ++i) value = value << 8 | p[i];
    return value;
}

static unsigned width_of(char field)
{
    switch (field) {
    case '1': return 1;
    case '2': return 2;
    case '4':
    case 'r': return 4;
    case '8': return 8;
    default: return 0;
    }
}

static size_t record_size(const InstCartRecord *record)
{
    size_t total = 0;
    if (!record->widths) return 0;
    for (const char *w = record->widths; *w; ++w) {
        if (*w == ' ') continue;
        const unsigned width = width_of(*w);
        if (!width) return 0;
        total += width;
    }
    return total;
}

static size_t size_of_type(const InstCartLayout *layout, long type, unsigned depth)
{
    if (type < 0 || type >= layout->type_count || depth > INST_CART_MAX_DEPTH) return 0;
    const InstCartType *t = &layout->types[type];
    switch (t->kind) {
    case INST_CART_RECORD: return record_size(&t->record);
    case INST_CART_VARIANT: {
        size_t largest = 0;
        if (!t->select.cases) return 0;
        for (unsigned i = 0; i < t->select.case_count; ++i) {
            const size_t size = size_of_type(layout, t->select.cases[i].type, depth + 1);
            if (size > largest) largest = size;
        }
        return largest;
    }
    case INST_CART_SLOTS: return (size_t)t->slots.count * t->slots.stride + size_of_type(layout, t->slots.rest, depth + 1);
    case INST_CART_TAIL:
    case INST_CART_COUNTED:
    case INST_CART_CHAIN:
    case INST_CART_PACKED:
    case INST_CART_LEAF:
    case INST_CART_PLANES:
    case INST_CART_DIRECTORY:
    case INST_CART_DIRECTORY_EACH:
    case INST_CART_DIRECTORY_TAGGED:
    default: return 0;
    }
}

size_t inst_cart_type_size(const InstCartLayout *layout, InstCartTypeId type)
{
    return layout && layout->types ? size_of_type(layout, type, 0) : 0;
}

/* Layout analysis. */

static bool id_ok(const InstCartLayout *layout, InstCartTypeId id, bool allow_raw)
{
    if (id < layout->type_count) return true;
    return allow_raw && id == INST_CART_RAW;
}

/** Whether a record has a scalar field of exactly this offset and width, never a reference. */
static bool field_at(const InstCartRecord *record, size_t offset, unsigned width)
{
    size_t at = 0;
    for (const char *w = record->widths; *w; ++w) {
        if (*w == ' ') continue;
        const unsigned field = width_of(*w);
        if (at == offset) return *w != 'r' && field == width;
        if (at > offset) return false;
        at += field;
    }
    return false;
}

/** Checks that a tag of the given place sits on whole scalar fields of a record type, or at least inside it. */
static bool tag_fits(const InstCartLayout *layout, InstCartTypeId type, size_t offset, unsigned width)
{
    const InstCartType *t = &layout->types[type];
    if (t->kind == INST_CART_RECORD) return field_at(&t->record, offset, width);
    const size_t size = size_of_type(layout, type, 0);
    return size && offset + width <= size;
}

static bool tag_width_ok(unsigned width)
{
    return width == 1 || width == 2 || width == 4;
}

static bool select_shape(const InstCartSelect *select)
{
    return tag_width_ok(select->width) && select->cases && select->case_count;
}

static int check_expr(const InstCartLayout *layout, long type, const InstCartExpr *expr, InstCartTypeId record)
{
    if (expr->term_count < 1 || expr->term_count > 2 || !expr->divide)
        return fail_layout(layout, type, "an expression needs 1 or 2 terms and a divisor");
    for (unsigned i = 0; i < expr->term_count; ++i) {
        const InstCartTerm *term = &expr->terms[i];
        if (!tag_width_ok(term->width))
            return fail_layout(layout, type, "an expression term has width %u", term->width);
        if (!tag_fits(layout, record, term->offset, term->width))
            return fail_layout(layout, type, "an expression term at %u is not a whole scalar field", term->offset);
    }
    return 0;
}

static int check_record(const InstCartLayout *layout, InstCartTypeId id, const size_t *sizes)
{
    const InstCartRecord *record = &layout->types[id].record;
    unsigned refs = 0;
    if (!record->widths || !sizes[id]) return fail_layout(layout, id, "a record needs fields of width 1, 2, 4, 8 or r");
    for (const char *w = record->widths; *w; ++w) refs += *w == 'r';
    const bool listed = !refs || record->refs;
    if (refs != record->ref_count || !listed)
        return fail_layout(layout, id, "the record has %u reference fields and %u reference targets", refs, record->ref_count);
    for (unsigned i = 0; i < refs; ++i)
        if (!id_ok(layout, record->refs[i].target, false))
            return fail_layout(layout, id, "reference %u names a type past the layout", i);
    return 0;
}

/** Checks one case of a selector: its type, the place of its tag and that no earlier case has the tag. */
static int check_case(const InstCartLayout *layout, InstCartTypeId id, unsigned i, const size_t *sizes)
{
    const InstCartType *t = &layout->types[id];
    const InstCartCase *cases = t->select.cases;
    const InstCartTypeId type = cases[i].type;
    if (!id_ok(layout, type, false)) return fail_layout(layout, id, "case %u names a type past the layout", i);
    if (t->kind == INST_CART_VARIANT && !sizes[type]) return fail_layout(layout, id, "case %u has no fixed size", i);
    if (!tag_fits(layout, type, t->select.offset, t->select.width))
        return fail_layout(layout, id, "the tag of case %u is not a whole scalar field", i);
    for (unsigned j = 0; j < i; ++j)
        if (cases[j].tag == cases[i].tag) return fail_layout(layout, id, "tag %u is listed twice", cases[i].tag);
    return 0;
}

static int check_select(const InstCartLayout *layout, InstCartTypeId id, const size_t *sizes)
{
    const InstCartSelect *select = &layout->types[id].select;
    if (!select_shape(select)) return fail_layout(layout, id, "a selector needs a width of 1, 2 or 4 and cases");
    for (unsigned i = 0; i < select->case_count; ++i)
        if (check_case(layout, id, i, sizes)) return -1;
    return 0;
}

/** Whether slots have a count, a stride, a rest record and a selector that steps over whole tags. */
static bool slots_shape(const InstCartLayout *layout, const InstCartType *t)
{
    const typeof(t->slots) *s = &t->slots;
    if (!s->count || !s->stride) return false;
    if (!id_ok(layout, s->rest, false) || layout->types[s->rest].kind != INST_CART_RECORD) return false;
    return select_shape(&s->select) && s->select.step >= s->select.width;
}

static int check_slots(const InstCartLayout *layout, InstCartTypeId id, const size_t *sizes)
{
    const InstCartType *t = &layout->types[id];
    const typeof(t->slots) *s = &t->slots;
    if (!slots_shape(layout, t)) return fail_layout(layout, id, "slots need a count, a stride, a rest record and a selector");
    for (unsigned i = 0; i < s->select.case_count; ++i) {
        const InstCartTypeId type = s->select.cases[i].type;
        if (!id_ok(layout, type, false) || !sizes[type] || sizes[type] > s->stride)
            return fail_layout(layout, id, "slot case %u is not a type of at most %u bytes", i, s->stride);
    }
    const size_t slots = (size_t)s->count * s->stride;
    for (unsigned i = 0; i < s->count; ++i) {
        const size_t at = (size_t)s->select.offset + (size_t)i * s->select.step;
        if (at < slots || !field_at(&layout->types[s->rest].record, at - slots, s->select.width))
            return fail_layout(layout, id, "the tag of slot %u is not a whole scalar field of the rest record", i);
    }
    return 0;
}

/** Whether two types are in the layout and of fixed size. */
static bool pair_fixed(const InstCartLayout *layout, InstCartTypeId first, InstCartTypeId second, const size_t *sizes)
{
    if (!id_ok(layout, first, false) || !id_ok(layout, second, false)) return false;
    return sizes[first] && sizes[second];
}

static int check_tail(const InstCartLayout *layout, InstCartTypeId id, const size_t *sizes)
{
    const InstCartType *t = &layout->types[id];
    if (pair_fixed(layout, t->tail.head, t->tail.element, sizes)) return 0;
    return fail_layout(layout, id, "a tail needs a head and an element of fixed size");
}

static int check_counted(const InstCartLayout *layout, InstCartTypeId id, const size_t *sizes)
{
    const InstCartType *t = &layout->types[id];
    if (!pair_fixed(layout, t->counted.head, t->counted.element, sizes))
        return fail_layout(layout, id, "a counted array needs a head and an element of fixed size");
    return check_expr(layout, id, &t->counted.count, t->counted.head);
}

static int check_chain(const InstCartLayout *layout, InstCartTypeId id, const size_t *sizes)
{
    const InstCartType *t = &layout->types[id];
    if (!pair_fixed(layout, t->chain.head, t->chain.block, sizes))
        return fail_layout(layout, id, "a chain needs a head and a block of fixed size");
    if (check_expr(layout, id, &t->chain.count, t->chain.head)) return -1;
    return check_expr(layout, id, &t->chain.payload, t->chain.block);
}

static int check_leaf(const InstCartLayout *layout, InstCartTypeId id, const size_t *sizes)
{
    const InstCartTypeId inner = layout->types[id].inner;
    if (id_ok(layout, inner, false) && sizes[inner]) return 0;
    return fail_layout(layout, id, "a leaf needs a record type of fixed size");
}

static int check_planes(const InstCartLayout *layout, InstCartTypeId id)
{
    const InstCartTypeId inner = layout->types[id].inner;
    if (!id_ok(layout, inner, false) || layout->types[inner].kind != INST_CART_RECORD || layout->types[inner].record.ref_count)
        return fail_layout(layout, id, "a plane leaf needs a record with no reference");
    return 0;
}

static int check_directory(const InstCartLayout *layout, InstCartTypeId id)
{
    const InstCartType *t = &layout->types[id];
    if (t->directory.count && !t->directory.sections) return fail_layout(layout, id, "a directory names sections it does not list");
    for (unsigned i = 0; i < t->directory.count; ++i)
        if (!id_ok(layout, t->directory.sections[i], true)) return fail_layout(layout, id, "section %u is past the layout", i);
    return 0;
}

static int check_type(const InstCartLayout *layout, InstCartTypeId id, const size_t *sizes)
{
    const InstCartType *t = &layout->types[id];
    switch (t->kind) {
    case INST_CART_RECORD: return check_record(layout, id, sizes);
    case INST_CART_VARIANT:
    case INST_CART_DIRECTORY_TAGGED: return check_select(layout, id, sizes);
    case INST_CART_SLOTS: return check_slots(layout, id, sizes);
    case INST_CART_TAIL: return check_tail(layout, id, sizes);
    case INST_CART_COUNTED: return check_counted(layout, id, sizes);
    case INST_CART_CHAIN: return check_chain(layout, id, sizes);
    case INST_CART_PACKED:
        return id_ok(layout, t->inner, true) ? 0 : fail_layout(layout, id, "the packed type is past the layout");
    case INST_CART_LEAF: return check_leaf(layout, id, sizes);
    case INST_CART_PLANES: return check_planes(layout, id);
    case INST_CART_DIRECTORY: return check_directory(layout, id);
    case INST_CART_DIRECTORY_EACH:
        return id_ok(layout, t->inner, false) ? 0 : fail_layout(layout, id, "the section type is past the layout");
    default: return fail_layout(layout, id, "unknown kind %u", (unsigned)t->kind);
    }
}

enum { BASE_NONE, BASE_DIRECTORY, BASE_COUNTED };

static bool is_directory(InstCartKind kind)
{
    return kind == INST_CART_DIRECTORY || kind == INST_CART_DIRECTORY_EACH || kind == INST_CART_DIRECTORY_TAGGED;
}

/** Where the walk over the types of a layout stands: how deep, and what a reference counts from. */
typedef struct Visit {
    const InstCartLayout *layout;
    const bool *packed;
    unsigned depth;
    int base;
} Visit;

static int visit(const Visit *at, InstCartTypeId id);

/** Goes one type deeper. */
static Visit deeper(const Visit *at, int base)
{
    return (Visit){at->layout, at->packed, at->depth + 1, base};
}

/** Goes from a directory into its sections. A packed directory is rebuilt, so nothing in it can be counted from. */
static Visit into_sections(const Visit *at, InstCartTypeId id)
{
    return deeper(at, at->packed[id] ? BASE_NONE : BASE_DIRECTORY);
}

static int visit_pair(const Visit *at, InstCartTypeId first, InstCartTypeId second)
{
    return visit(at, first) || visit(at, second) ? -1 : 0;
}

static int visit_cases(const Visit *at, const InstCartSelect *select)
{
    for (unsigned i = 0; i < select->case_count; ++i)
        if (visit(at, select->cases[i].type)) return -1;
    return 0;
}

static int visit_slots(const Visit *at, const InstCartType *t)
{
    return visit(at, t->slots.rest) ? -1 : visit_cases(at, &t->slots.select);
}

static int visit_refs(const Visit *at, InstCartTypeId id)
{
    const InstCartLayout *layout = at->layout;
    const InstCartRecord *record = &layout->types[id].record;
    const Visit inside = deeper(at, at->base);
    for (unsigned i = 0; i < record->ref_count; ++i) {
        const InstCartRef *ref = &record->refs[i];
        if (at->base == BASE_NONE)
            return fail_layout(layout, id, "a reference needs an enclosing in place directory or counted array");
        if (at->base == BASE_COUNTED && ref->section) return fail_layout(layout, id, "a counted array has only section 0");
        if (at->packed[ref->target]) return fail_layout(layout, id, "a reference may not reach a packed node");
        if (visit(&inside, ref->target)) return -1;
    }
    return 0;
}

static int visit_sections(const Visit *at, InstCartTypeId id)
{
    const InstCartType *t = &at->layout->types[id];
    const Visit sections = into_sections(at, id);
    for (unsigned i = 0; i < t->directory.count; ++i)
        if (t->directory.sections[i] != INST_CART_RAW && visit(&sections, t->directory.sections[i])) return -1;
    return 0;
}

/** Follows the types a type contains. */
static int visit_inside(const Visit *at, InstCartTypeId id)
{
    const InstCartType *t = &at->layout->types[id];
    const Visit same = deeper(at, at->base), counted = deeper(at, BASE_COUNTED), none = deeper(at, BASE_NONE),
                sections = into_sections(at, id);
    switch (t->kind) {
    case INST_CART_RECORD: return visit_refs(at, id);
    case INST_CART_VARIANT: return visit_cases(&same, &t->select);
    case INST_CART_DIRECTORY_TAGGED: return visit_cases(&sections, &t->select);
    case INST_CART_SLOTS: return visit_slots(&same, t);
    case INST_CART_TAIL: return visit_pair(&same, t->tail.head, t->tail.element);
    case INST_CART_COUNTED: return visit_pair(&counted, t->counted.head, t->counted.element);
    case INST_CART_CHAIN: return visit_pair(&same, t->chain.head, t->chain.block);
    case INST_CART_PACKED: return t->inner == INST_CART_RAW ? 0 : visit(&none, t->inner);
    case INST_CART_LEAF:
    case INST_CART_PLANES: return visit(&same, t->inner);
    case INST_CART_DIRECTORY_EACH: return visit(&sections, t->inner);
    case INST_CART_DIRECTORY: return visit_sections(at, id);
    default: return 0;
    }
}

/** Follows a type and the types it contains, for the nesting limit and the reference rules. */
static int visit(const Visit *at, InstCartTypeId id)
{
    if (at->depth > INST_CART_MAX_DEPTH)
        return fail_layout(at->layout, id, "nested deeper than %u types or cyclic", INST_CART_MAX_DEPTH);
    const InstCartKind kind = at->layout->types[id].kind;
    if (at->packed[id] && kind != INST_CART_PACKED && !is_directory(kind))
        return fail_layout(at->layout, id, "a packed node sits only at the root or as a directory section");
    return visit_inside(at, id);
}

static bool case_packed(const InstCartSelect *select, const bool *packed)
{
    for (unsigned i = 0; i < select->case_count; ++i)
        if (packed[select->cases[i].type]) return true;
    return false;
}

static bool section_packed(const InstCartType *t, const bool *packed)
{
    for (unsigned i = 0; i < t->directory.count; ++i)
        if (t->directory.sections[i] != INST_CART_RAW && packed[t->directory.sections[i]]) return true;
    return false;
}

static bool pair_packed(const bool *packed, InstCartTypeId first, InstCartTypeId second)
{
    return packed[first] || packed[second];
}

/** Whether a type reaches a packed node through the types it contains (references do not count). */
static bool reaches(const InstCartLayout *layout, InstCartTypeId id, const bool *packed)
{
    const InstCartType *t = &layout->types[id];
    switch (t->kind) {
    case INST_CART_PACKED: return true;
    case INST_CART_VARIANT:
    case INST_CART_DIRECTORY_TAGGED: return case_packed(&t->select, packed);
    case INST_CART_SLOTS: return packed[t->slots.rest] || case_packed(&t->slots.select, packed);
    case INST_CART_TAIL: return pair_packed(packed, t->tail.head, t->tail.element);
    case INST_CART_COUNTED: return pair_packed(packed, t->counted.head, t->counted.element);
    case INST_CART_CHAIN: return pair_packed(packed, t->chain.head, t->chain.block);
    case INST_CART_LEAF:
    case INST_CART_PLANES:
    case INST_CART_DIRECTORY_EACH: return packed[t->inner];
    case INST_CART_DIRECTORY: return section_packed(t, packed);
    case INST_CART_RECORD:
    default: return false;
    }
}

/** Fills the fixed sizes and the packed reach of a layout and checks every type of it. */
static int analyze_types(const InstCartLayout *layout, size_t *size, bool *reach)
{
    for (unsigned i = 0; i < layout->type_count; ++i) size[i] = size_of_type(layout, (long)i, 0);
    for (unsigned i = 0; i < layout->type_count; ++i)
        if (check_type(layout, (InstCartTypeId)i, size)) return -1;
    for (unsigned pass = 0, changed = 1; changed && pass <= layout->type_count; ++pass) {
        changed = 0;
        for (unsigned i = 0; i < layout->type_count; ++i)
            if (!reach[i] && reaches(layout, (InstCartTypeId)i, reach)) reach[i] = changed = 1;
    }
    const Visit root = {layout, reach, 0, BASE_NONE};
    return visit(&root, layout->root);
}

/**
 * Checks a layout and computes the fixed size and the packed reach of each type.
 * @param layout The layout.
 * @param sizes Receives a malloc'd array, nullptr to discard.
 * @param packed Receives a malloc'd array, nullptr to discard.
 * @return 0 when the layout holds, else -1 with EINVAL.
 */
static int analyze(const InstCartLayout *layout, size_t **sizes, bool **packed)
{
    error_text[0] = '\0';
    const bool typed = layout && layout->types && layout->type_count;
    if (!typed || layout->root >= layout->type_count) {
        snprintf(error_text, sizeof error_text, "layout %s has no types or a root past them", layout_name(layout));
        errno = EINVAL;
        return -1;
    }
    size_t *size = calloc(layout->type_count, sizeof *size);
    bool *reach = calloc(layout->type_count, sizeof *reach);
    const int status = size && reach ? analyze_types(layout, size, reach) : no_memory();
    if (status || !sizes) free(size);
    else *sizes = size;
    if (status || !packed) free(reach);
    else *packed = reach;
    return status;
}

int inst_cart_layout_check(const InstCartLayout *layout)
{
    return analyze(layout, nullptr, nullptr);
}

/* The walk. */

static bool palindrome(const uint8_t *p, unsigned width)
{
    for (unsigned a = 0, b = width - 1; a < b; ++a, --b)
        if (p[a] != p[b]) return false;
    return true;
}

/** Whether no field was typed over the bytes yet. */
static bool map_clear(const Scan *s, size_t at, unsigned width)
{
    for (unsigned i = 0; i < width; ++i)
        if (s->map[at + i]) return false;
    return true;
}

/** Whether the bytes are typed as one scalar of this width already. */
static bool map_same(const Scan *s, size_t at, unsigned width)
{
    if (s->map[at] != width) return false;
    for (unsigned i = 1; i < width; ++i)
        if (s->map[at + i] != CONT) return false;
    return true;
}

/** Whether the scalar typed over a byte, if any, reads the same swapped or not. */
static bool typed_harmless(const Scan *s, size_t start)
{
    if (!s->map[start]) return true;
    while (s->map[start] == CONT && start) --start;
    const unsigned other = s->map[start];
    if (other < 2 || other == CONT) return true;
    return start + other <= s->bytes && palindrome(s->data + start, other);
}

/** Whether the bytes and every scalar typed over them read the same swapped or not. */
static bool map_harmless(const Scan *s, size_t at, unsigned width)
{
    if (!palindrome(s->data + at, width)) return false;
    for (unsigned i = 0; i < width; ++i)
        if (!typed_harmless(s, at + i)) return false;
    return true;
}

/**
 * Types the bytes of one scalar. Records may share bytes (the build tools reuse equal runs), so a second claim of
 * the same bytes is a conflict only when the byte order matters: unless both fields read the same swapped or not.
 */
static int mark(Run *c, InstCartTypeId type, size_t at, unsigned width)
{
    Scan *s = &c->s;
    if (at > s->bytes || width > s->bytes - at) return fail(c, type, at, EILSEQ, "a field of %u bytes runs past the data", width);
    if (!s->map) return 0;
    if (map_clear(s, at, width)) {
        s->map[at] = (uint8_t)width;
        for (unsigned i = 1; i < width; ++i) s->map[at + i] = CONT;
        return 0;
    }
    if (map_same(s, at, width) || map_harmless(s, at, width)) return 0;
    return fail(c, type, at, EILSEQ, "bytes typed with two different scalar widths (%u here, another field overlaps)", width);
}

/** The slot of a key in the open addressing table: the one that holds it, else the free one it takes. */
static size_t seen_slot(const uint64_t *table, size_t capacity, uint64_t key)
{
    size_t slot = (size_t)((key * 0x9E3779B97F4A7C15ull) >> 20) % capacity;
    while (table[slot] && table[slot] != key) slot = (slot + 1) % capacity;
    return slot;
}

static int seen_grow(Scan *s)
{
    const size_t capacity = s->seen_capacity ? s->seen_capacity * 2 : 64;
    uint64_t *table = calloc(capacity, sizeof *table);
    if (!table) return no_memory();
    for (size_t i = 0; i < s->seen_capacity; ++i)
        if (s->seen[i]) table[seen_slot(table, capacity, s->seen[i])] = s->seen[i];
    free(s->seen);
    s->seen = table;
    s->seen_capacity = capacity;
    return 0;
}

static int seen_add(Run *c, InstCartTypeId type, size_t at)
{
    Scan *s = &c->s;
    if ((s->seen_count + 1) * 2 > s->seen_capacity && seen_grow(s)) return -1;
    const uint64_t key = ((uint64_t)type << 32 | (uint32_t)at) + 1u;
    const size_t slot = seen_slot(s->seen, s->seen_capacity, key);
    if (s->seen[slot] == key) return 0;
    s->seen[slot] = key;
    ++s->seen_count;
    return 1;
}

static void scan_release(Scan *s)
{
    free(s->map);
    free(s->planes);
    free(s->seen);
    *s = (Scan){0};
}

static bool find_case(const InstCartSelect *select, uint32_t tag, InstCartTypeId *type)
{
    for (unsigned i = 0; i < select->case_count; ++i)
        if (select->cases[i].tag == tag) {
            *type = select->cases[i].type;
            return true;
        }
    return false;
}

static int eval(Run *c, InstCartTypeId type, const InstCartExpr *expr, const uint8_t *record, size_t at, uint32_t *out)
{
    uint64_t value = expr->multiply;
    for (unsigned i = 0; i < expr->term_count; ++i) {
        const uint32_t factor = rd(c, record + expr->terms[i].offset, expr->terms[i].width);
        if (factor && value > UINT64_MAX / factor) return fail(c, type, at, EOVERFLOW, "a count expression overflows");
        value *= factor;
    }
    value /= expr->divide;
    if (value > UINT32_MAX) return fail(c, type, at, EOVERFLOW, "a count expression overflows");
    *out = (uint32_t)value;
    return 0;
}

/**
 * Reads the words of a directory.
 * @param c The run.
 * @param type The directory type, for messages.
 * @param p The directory bytes.
 * @param size Its extent.
 * @param exact Require the end word to equal the extent, else up to 7 bytes may follow it.
 * @param zero Require the bytes after the end word to be zero.
 * @param rel Receives n + 1 malloc'd offsets: the section starts, then the end.
 * @param count Receives n.
 * @return 0, or -1 with EILSEQ.
 */
static int dir_parse(Run *c, InstCartTypeId type, const uint8_t *p, size_t size, bool exact, bool zero, uint32_t **rel,
                     uint32_t *count)
{
    if (size < 8) return fail(c, type, 0, EILSEQ, "a directory of %zu bytes is shorter than its 8 byte head", size);
    const uint32_t n = rd(c, p, 4);
    if ((size_t)n + 2 > size / 4) return fail(c, type, 0, EILSEQ, "directory count %u does not fit %zu bytes", n, size);
    const size_t head = 4 * ((size_t)n + 2);
    const uint32_t end = rd(c, p + 4 + 4 * (size_t)n, 4);
    if (end < head || end > size) return fail(c, type, 4 + 4 * (size_t)n, EILSEQ, "directory end %u is outside %zu bytes", end, size);
    if (exact ? end != size : size - end > STREAM_TAIL)
        return fail(c, type, 4 + 4 * (size_t)n, EILSEQ, "directory end %u is not the extent %zu", end, size);
    if (zero)
        for (size_t i = end; i < size; ++i)
            if (p[i]) return fail(c, type, i, EILSEQ, "nonzero bytes after the directory end");
    uint32_t *offsets = malloc(((size_t)n + 1) * sizeof *offsets);
    if (!offsets) return no_memory();
    for (uint32_t i = 0; i < n; ++i) offsets[i] = rd(c, p + 4 + 4 * (size_t)i, 4);
    offsets[n] = end;
    for (uint32_t i = 0; i < n; ++i)
        if (offsets[i] < head || offsets[i] > offsets[i + 1]) {
            fail(c, type, 4 + 4 * (size_t)i, EILSEQ, "section %u starts at %u, outside %zu to %u", i, offsets[i], head, offsets[i + 1]);
            free(offsets);
            return -1;
        }
    *rel = offsets;
    *count = n;
    return 0;
}

/**
 * Picks the type of one directory section.
 * @param c The run.
 * @param dir The directory type.
 * @param index The section.
 * @param p The section bytes.
 * @param length Their length.
 * @param out Receives the type or INST_CART_RAW.
 * @return 0, or -1 with EILSEQ for a tag that is outside the section or has no case.
 */
static int section_type(Run *c, InstCartTypeId dir, uint32_t index, const uint8_t *p, size_t length, InstCartTypeId *out)
{
    const InstCartType *t = &c->layout->types[dir];
    *out = INST_CART_RAW;
    if (t->kind == INST_CART_DIRECTORY) {
        if (index < t->directory.count) *out = t->directory.sections[index];
        return 0;
    }
    if (t->kind == INST_CART_DIRECTORY_EACH) {
        *out = t->inner;
        return 0;
    }
    if (!length) return 0;
    if ((size_t)t->select.offset + t->select.width > length)
        return fail(c, dir, 0, EILSEQ, "section %u of %zu bytes has no room for its tag", index, length);
    const uint32_t tag = rd(c, p + t->select.offset, t->select.width);
    if (!find_case(&t->select, tag, out)) return fail(c, dir, 0, EILSEQ, "section %u has unknown tag %u", index, tag);
    return 0;
}

/** Types the bytes of a plane leaf and keeps its run for the reversal after the walk. */
static int add_planes(Run *c, InstCartTypeId t, size_t at, uint32_t stride, uint32_t count)
{
    Scan *s = &c->s;
    for (size_t i = 0; i < (size_t)stride * count; ++i)
        if (mark(c, t, at + i, 1)) return -1;
    if (s->plane_count == s->plane_capacity) {
        const size_t capacity = s->plane_capacity ? s->plane_capacity * 2 : 8;
        PlaneRun *grown = realloc(s->planes, capacity * sizeof *grown);
        if (!grown) return no_memory();
        s->planes = grown;
        s->plane_capacity = capacity;
    }
    s->planes[s->plane_count++] = (PlaneRun){at, count, c->layout->types[t].inner};
    return 0;
}

static int scan_leaf(Run *c, InstCartTypeId t, size_t at, size_t limit, const Bases *bases, unsigned depth, bool planes)
{
    const InstCartType *ty = &c->layout->types[t];
    Scan *s = &c->s;
    if (at > limit || limit - at < 8) return fail(c, t, at, EILSEQ, "a leaf head runs past its extent");
    if (mark(c, t, at, 4) || mark(c, t, at + 4, 4)) return -1;
    const uint32_t stride = rd(c, s->data + at, 4), count = rd(c, s->data + at + 4, 4);
    if (!count) return 0;
    if (stride != c->size[ty->inner])
        return fail(c, t, at, EILSEQ, "stride %u is not the %zu bytes of its record", stride, c->size[ty->inner]);
    if (count > (limit - at - 8) / stride) return fail(c, t, at + 4, EILSEQ, "count %u is out of bounds", count);
    if (planes) {
        if (s->map && add_planes(c, t, at + 8, stride, count)) return -1;
        ++c->census->plane_leaves;
        return 0;
    }
    for (uint32_t i = 0; i < count; ++i)
        if (scan(c, ty->inner, at + 8 + (size_t)i * stride, at + 8 + (size_t)(i + 1) * stride, bases, depth + 1)) return -1;
    return 0;
}

static int scan_directory(Run *c, InstCartTypeId t, size_t at, size_t limit, unsigned depth)
{
    uint32_t *rel = nullptr, n = 0;
    Scan *s = &c->s;
    if (at > limit) return fail(c, t, at, EILSEQ, "directory past its extent");
    if (dir_parse(c, t, s->data + at, limit - at, false, false, &rel, &n)) return -1;
    size_t *starts = malloc(((size_t)n + 1) * sizeof *starts);
    int status = -1;
    if (!starts) {
        no_memory();
        goto done;
    }
    for (uint32_t i = 0; i <= n; ++i) starts[i] = at + rel[i];
    for (uint32_t i = 0; i < n + 2; ++i)
        if (mark(c, t, at + 4 * (size_t)i, 4)) goto done;
    const Bases bases = {starts, n};
    for (uint32_t i = 0; i < n; ++i) {
        InstCartTypeId sub;
        if (starts[i + 1] == starts[i]) continue;
        if (section_type(c, t, i, s->data + starts[i], starts[i + 1] - starts[i], &sub)) goto done;
        if (sub != INST_CART_RAW && scan(c, sub, starts[i], starts[i + 1], &bases, depth + 1)) goto done;
    }
    ++c->census->directories;
    status = 0;
done:
    free(starts);
    free(rel);
    return status;
}

/** Follows one reference field, once per target. */
static int scan_ref(Run *c, InstCartTypeId t, const InstCartRef *ref, size_t p, const Bases *bases, unsigned depth)
{
    const uint32_t value = rd(c, c->s.data + p, 4);
    if (!value || value == UINT32_MAX) return 0;
    if (!bases || ref->section >= bases->count)
        return fail(c, t, p, EILSEQ, "a reference names section %u outside its directory", ref->section);
    const size_t base = bases->start[ref->section], end = bases->start[ref->section + 1];
    if (value >= end - base) return fail(c, t, p, EILSEQ, "reference %u is past its section of %zu bytes", value, end - base);
    ++c->census->references;
    const int fresh = seen_add(c, ref->target, base + value);
    if (fresh <= 0) return fresh;
    return scan(c, ref->target, base + value, end, bases, depth + 1);
}

static int scan_record(Run *c, InstCartTypeId t, size_t at, size_t limit, const Bases *bases, unsigned depth)
{
    const InstCartRecord *record = &c->layout->types[t].record;
    const size_t size = c->size[t];
    unsigned next = 0;
    size_t p = at;
    if (size > limit - at) return fail(c, t, at, EILSEQ, "a record of %zu bytes does not fit %zu", size, limit - at);
    for (const char *w = record->widths; *w; ++w) {
        if (*w == ' ') continue;
        const unsigned width = width_of(*w);
        if (mark(c, t, p, width)) return -1;
        if (*w == 'r' && scan_ref(c, t, &record->refs[next++], p, bases, depth)) return -1;
        p += width;
    }
    ++c->census->records;
    return 0;
}

static int scan_variant(Run *c, InstCartTypeId t, size_t at, size_t limit, const Bases *bases, unsigned depth)
{
    const InstCartSelect *select = &c->layout->types[t].select;
    InstCartTypeId pick;
    if ((size_t)select->offset + select->width > limit - at) return fail(c, t, at, EILSEQ, "no room for the tag");
    const uint32_t tag = rd(c, c->s.data + at + select->offset, select->width);
    if (!find_case(select, tag, &pick)) return fail(c, t, at, EILSEQ, "unknown tag %u", tag);
    return scan(c, pick, at, limit, bases, depth + 1);
}

static int scan_slots(Run *c, InstCartTypeId t, size_t at, size_t limit, const Bases *bases, unsigned depth)
{
    const InstCartType *ty = &c->layout->types[t];
    const typeof(ty->slots) *sl = &ty->slots;
    const size_t total = c->size[t], slots = (size_t)sl->count * sl->stride;
    if (total > limit - at) return fail(c, t, at, EILSEQ, "slots of %zu bytes do not fit %zu", total, limit - at);
    if (scan(c, sl->rest, at + slots, at + total, bases, depth + 1)) return -1;
    for (unsigned i = 0; i < sl->count; ++i) {
        InstCartTypeId pick;
        const size_t tag_at = (size_t)sl->select.offset + (size_t)i * sl->select.step;
        if (tag_at + sl->select.width > total) return fail(c, t, at, EILSEQ, "the tag of slot %u is outside the slots", i);
        const uint32_t tag = rd(c, c->s.data + at + tag_at, sl->select.width);
        const size_t slot = at + (size_t)i * sl->stride;
        if (!find_case(&sl->select, tag, &pick)) return fail(c, t, slot, EILSEQ, "slot %u has unknown tag %u", i, tag);
        if (scan(c, pick, slot, slot + sl->stride, bases, depth + 1)) return -1;
    }
    return 0;
}

static int fail_head(const Run *c, InstCartTypeId t, size_t at, size_t head, size_t limit)
{
    return fail(c, t, at, EILSEQ, "the head of %zu bytes does not fit %zu", head, limit - at);
}

static int scan_tail(Run *c, InstCartTypeId t, size_t at, size_t limit, const Bases *bases, unsigned depth)
{
    const InstCartType *ty = &c->layout->types[t];
    const size_t head = c->size[ty->tail.head], element = c->size[ty->tail.element];
    if (head > limit - at) return fail_head(c, t, at, head, limit);
    if (scan(c, ty->tail.head, at, at + head, bases, depth + 1)) return -1;
    for (size_t p = at + head; element <= limit - p; p += element)
        if (scan(c, ty->tail.element, p, p + element, bases, depth + 1)) return -1;
    return 0;
}

static int scan_counted(Run *c, InstCartTypeId t, size_t at, size_t limit, unsigned depth)
{
    const InstCartType *ty = &c->layout->types[t];
    const size_t head = c->size[ty->counted.head], element = c->size[ty->counted.element];
    const size_t array[2] = {at, limit};
    const Bases own = {array, 1};
    uint32_t count = 0;
    if (head > limit - at) return fail_head(c, t, at, head, limit);
    if (eval(c, t, &ty->counted.count, c->s.data + at, at, &count)) return -1;
    if (count > (limit - at - head) / element) return fail(c, t, at, EILSEQ, "count %u is out of bounds", count);
    if (scan(c, ty->counted.head, at, at + head, &own, depth + 1)) return -1;
    for (uint32_t i = 0; i < count; ++i) {
        const size_t p = at + head + (size_t)i * element;
        if (scan(c, ty->counted.element, p, p + element, &own, depth + 1)) return -1;
    }
    return 0;
}

static int scan_chain(Run *c, InstCartTypeId t, size_t at, size_t limit, const Bases *bases, unsigned depth)
{
    const InstCartType *ty = &c->layout->types[t];
    const size_t head = c->size[ty->chain.head], block = c->size[ty->chain.block];
    uint32_t count = 0;
    size_t p = at + head;
    if (head > limit - at) return fail_head(c, t, at, head, limit);
    if (eval(c, t, &ty->chain.count, c->s.data + at, at, &count)) return -1;
    if (scan(c, ty->chain.head, at, at + head, bases, depth + 1)) return -1;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t payload = 0;
        if (block > limit - p) return fail(c, t, p, EILSEQ, "block %u does not fit the extent", i);
        if (eval(c, t, &ty->chain.payload, c->s.data + p, p, &payload)) return -1;
        if (payload > limit - p - block) return fail(c, t, p, EILSEQ, "block %u payload of %u bytes is out of bounds", i, payload);
        if (scan(c, ty->chain.block, p, p + block, bases, depth + 1)) return -1;
        p += block + payload;
    }
    return 0;
}

static int scan(Run *c, InstCartTypeId t, size_t at, size_t limit, const Bases *bases, unsigned depth)
{
    if (depth > SCAN_DEPTH) return fail(c, t, at, EILSEQ, "the data nests deeper than %u levels", SCAN_DEPTH);
    if (at > limit || limit > c->s.bytes) return fail(c, t, at, EILSEQ, "extent %zu to %zu is outside the data", at, limit);
    switch (c->layout->types[t].kind) {
    case INST_CART_RECORD: return scan_record(c, t, at, limit, bases, depth);
    case INST_CART_VARIANT: return scan_variant(c, t, at, limit, bases, depth);
    case INST_CART_SLOTS: return scan_slots(c, t, at, limit, bases, depth);
    case INST_CART_TAIL: return scan_tail(c, t, at, limit, bases, depth);
    case INST_CART_COUNTED: return scan_counted(c, t, at, limit, depth);
    case INST_CART_CHAIN: return scan_chain(c, t, at, limit, bases, depth);
    case INST_CART_LEAF: return scan_leaf(c, t, at, limit, bases, depth, false);
    case INST_CART_PLANES: return scan_leaf(c, t, at, limit, bases, depth, true);
    case INST_CART_DIRECTORY:
    case INST_CART_DIRECTORY_EACH:
    case INST_CART_DIRECTORY_TAGGED: return scan_directory(c, t, at, limit, depth);
    case INST_CART_PACKED:
    default: return fail(c, t, at, EINVAL, "a packed node cannot sit inside an in place subtree");
    }
}

/* Conversion. */

static void reverse_bytes(uint8_t *p, unsigned width)
{
    for (unsigned a = 0, b = width - 1; a < b; ++a, --b) {
        const uint8_t value = p[a];
        p[a] = p[b];
        p[b] = value;
    }
}

static void reverse_field_planes(const InstCartRecord *record, uint8_t *planes, size_t count)
{
    unsigned offset = 0;
    for (const char *w = record->widths; *w; ++w) {
        if (*w == ' ') continue;
        const unsigned width = width_of(*w);
        for (unsigned a = offset, b = offset + width - 1; a < b; ++a, --b)
            for (size_t k = 0; k < count; ++k) {
                const uint8_t value = planes[a * count + k];
                planes[a * count + k] = planes[b * count + k];
                planes[b * count + k] = value;
            }
        offset += width;
    }
}

static int convert_inplace(Run *c, InstCartTypeId type, const uint8_t *in, size_t size, InstCartBuffer *out)
{
    const size_t base = out->size;
    int status = -1;
    if (buffer_append(out, in, size)) return -1;
    c->s = (Scan){.data = in, .bytes = size, .map = calloc(size + 1, 1)};
    if (!c->s.map) {
        no_memory();
        goto done;
    }
    if (scan(c, type, 0, size, nullptr, 0)) goto done;
    uint8_t *copy = out->bytes + base;
    for (size_t at = 0; at < size; ++at) {
        const uint8_t width = c->s.map[at];
        if (width >= 2 && width != CONT) {
            reverse_bytes(copy + at, width);
            c->census->swapped_bytes += width;
        } else if (!width) {
            ++c->census->raw_bytes;
        }
    }
    for (size_t i = 0; i < c->s.plane_count; ++i)
        reverse_field_planes(&c->layout->types[c->s.planes[i].record].record, copy + c->s.planes[i].at, c->s.planes[i].count);
    status = 0;
done:
    scan_release(&c->s);
    return status;
}

static bool rnc_magic_at(const uint8_t *p)
{
    const bool method = p[3] == 1 || p[3] == 2;
    return method && !memcmp(p, "RNC", 3);
}

static int convert_packed(Run *c, InstCartTypeId type, const uint8_t *in, size_t size, InstCartBuffer *out)
{
    const InstCartType *ty = &c->layout->types[type];
    if (size < RNC_HEADER || !rnc_magic_at(in))
        return fail(c, type, 0, EILSEQ, "the packed section of %zu bytes is not an RNC1 or RNC2 stream", size);
    const uint32_t unpacked = get_be32(in + 4), packed = get_be32(in + 8);
    if (packed > size - RNC_HEADER) return fail(c, type, 8, EILSEQ, "the stream names %u packed bytes in a section of %zu", packed, size);
    uint8_t *owned = nullptr;
    size_t length = 0;
    const uint8_t *bytes = inst_rnc_unpack_block(in, size, &owned, &length);
    if (!bytes || !owned) return fail(c, type, 0, EILSEQ, "the RNC stream is damaged (checksum or size)");
    int status = -1;
    if (length != unpacked) {
        fail(c, type, 4, EILSEQ, "the stream unpacked to %zu bytes, its head says %u", length, unpacked);
        goto done;
    }
    ++c->census->streams;
    if (ty->inner == INST_CART_RAW) {
        c->census->raw_bytes += length;
        status = buffer_append(out, bytes, length);
    } else {
        status = node_convert(c, ty->inner, bytes, length, out);
    }
done:
    free(owned);
    return status;
}

/** Gives the offset of the end of a rebuilt directory so far. */
static int rebuilt_offset(const Run *c, InstCartTypeId type, size_t length, uint32_t *offset)
{
    if (length > UINT32_MAX) return fail(c, type, 0, EOVERFLOW, "the rebuilt directory passes 4 GiB");
    *offset = (uint32_t)length;
    return 0;
}

/** Appends one section of a rebuilt directory, converted by its type. An empty section adds nothing. */
static int convert_section(Run *c, InstCartTypeId dir, uint32_t index, const uint8_t *section, size_t length,
                           InstCartBuffer *out)
{
    InstCartTypeId sub;
    if (!length) return 0;
    if (section_type(c, dir, index, section, length, &sub)) return -1;
    if (sub != INST_CART_RAW) return node_convert(c, sub, section, length, out);
    c->census->raw_bytes += length;
    return buffer_append(out, section, length);
}

/** Appends every section of a rebuilt directory after its head and writes the head's words. */
static int rebuild(Run *c, InstCartTypeId type, const uint8_t *in, const uint32_t *rel, uint32_t n, uint32_t *offsets,
                   InstCartBuffer *out)
{
    const size_t base = out->size, head = 4 * ((size_t)n + 2), first = align8(head);
    if (buffer_zero(out, first)) return -1;
    c->census->padding_bytes += first - head;
    for (uint32_t i = 0; i < n; ++i) {
        if (rebuilt_offset(c, type, out->size - base, &offsets[i])) return -1;
        if (convert_section(c, type, i, in + rel[i], rel[i + 1] - rel[i], out)) return -1;
        const size_t pad = align8(out->size - base) - (out->size - base);
        if (buffer_zero(out, pad)) return -1;
        c->census->padding_bytes += pad;
    }
    if (rebuilt_offset(c, type, out->size - base, &offsets[n])) return -1;
    put_le32(out->bytes + base, n);
    for (uint32_t i = 0; i <= n; ++i) put_le32(out->bytes + base + 4 + 4 * (size_t)i, offsets[i]);
    ++c->census->rebuilt;
    return 0;
}

static int convert_rebuilt(Run *c, InstCartTypeId type, const uint8_t *in, size_t size, InstCartBuffer *out)
{
    uint32_t *rel = nullptr, n = 0;
    if (dir_parse(c, type, in, size, false, true, &rel, &n)) return -1;
    uint32_t *offsets = calloc((size_t)n + 1, sizeof *offsets);
    const int status = offsets ? rebuild(c, type, in, rel, n, offsets, out) : no_memory();
    free(offsets);
    free(rel);
    return status;
}

static int node_convert(Run *c, InstCartTypeId type, const uint8_t *in, size_t size, InstCartBuffer *out)
{
    const InstCartType *ty = &c->layout->types[type];
    if (ty->kind == INST_CART_PACKED) return convert_packed(c, type, in, size, out);
    if (c->packed[type] && is_directory(ty->kind)) return convert_rebuilt(c, type, in, size, out);
    return convert_inplace(c, type, in, size, out);
}

static int run_open(Run *c, const InstCartLayout *layout, bool little, InstCartCensus *census, InstCartCensus *local)
{
    *c = (Run){.layout = layout, .little = little, .census = census ? census : local};
    return analyze(layout, &c->size, &c->packed);
}

static void run_close(Run *c)
{
    free(c->size);
    free(c->packed);
    scan_release(&c->s);
}

static void census_add(InstCartCensus *to, const InstCartCensus *from)
{
    to->streams += from->streams;
    to->rebuilt += from->rebuilt;
    to->directories += from->directories;
    to->records += from->records;
    to->plane_leaves += from->plane_leaves;
    to->references += from->references;
    to->swapped_bytes += from->swapped_bytes;
    to->raw_bytes += from->raw_bytes;
    to->padding_bytes += from->padding_bytes;
}

/** Whether a caller named a type inside a layout. */
static bool type_given(const InstCartLayout *layout, InstCartTypeId type)
{
    return layout && type < layout->type_count;
}

int inst_cart_convert(const InstCartLayout *layout, InstCartTypeId type, const uint8_t *cart, size_t size,
                      InstCartBuffer *out, InstCartCensus *census)
{
    InstCartCensus local = {0};
    Run run;
    const bool input = cart && size, output = out && !out->size;
    if (!input || !output || !type_given(layout, type)) {
        snprintf(error_text, sizeof error_text, "convert needs a layout, a type inside it, bytes and an empty output buffer");
        errno = EINVAL;
        return -1;
    }
    if (size > UINT32_MAX) {
        snprintf(error_text, sizeof error_text, "%zu bytes pass the 32 bit offsets of the pack", size);
        errno = EOVERFLOW;
        return -1;
    }
    if (run_open(&run, layout, false, nullptr, &local)) {
        run_close(&run);
        return -1;
    }
    const int status = node_convert(&run, type, cart, size, out);
    run_close(&run);
    if (status) inst_cart_buffer_free(out);
    else if (census) census_add(census, &local);
    return status;
}

/* Verification. */

static int verify_rebuilt(Run *c, InstCartTypeId type, const uint8_t *bytes, size_t size)
{
    uint32_t *rel = nullptr, n = 0;
    int status = -1;
    if (dir_parse(c, type, bytes, size, true, false, &rel, &n)) return -1;
    if (rel[0] != align8(4 * ((size_t)n + 2)) && n) {
        fail(c, type, 4, EILSEQ, "the first section starts at %u, not at the aligned head", rel[0]);
        goto done;
    }
    const bool empty_ok = n || rel[n] == 8;
    if (rel[n] % INST_CART_ALIGN || !empty_ok) {
        fail(c, type, 4 + 4 * (size_t)n, EILSEQ, "the directory end %u is not 8 byte aligned", rel[n]);
        goto done;
    }
    for (uint32_t i = 0; i < n; ++i) {
        InstCartTypeId sub;
        const size_t length = rel[i + 1] - rel[i];
        if (rel[i] % INST_CART_ALIGN) {
            fail(c, type, 4 + 4 * (size_t)i, EILSEQ, "section %u starts at %u, not 8 byte aligned", i, rel[i]);
            goto done;
        }
        if (!length) continue;
        if (section_type(c, type, i, bytes + rel[i], length, &sub)) goto done;
        if (sub != INST_CART_RAW && node_verify(c, sub, bytes + rel[i], length)) goto done;
    }
    ++c->census->rebuilt;
    status = 0;
done:
    free(rel);
    return status;
}

static int node_verify(Run *c, InstCartTypeId type, const uint8_t *bytes, size_t size)
{
    const InstCartType *ty = &c->layout->types[type];
    if (ty->kind == INST_CART_PACKED) {
        if (size >= 4 && rnc_magic_at(bytes)) return fail(c, type, 0, EILSEQ, "an RNC stream sits where its unpacked type belongs");
        return ty->inner == INST_CART_RAW ? 0 : node_verify(c, ty->inner, bytes, size);
    }
    if (c->packed[type] && is_directory(ty->kind)) return verify_rebuilt(c, type, bytes, size);
    c->s = (Scan){.data = bytes, .bytes = size};
    const int status = scan(c, type, 0, size, nullptr, 0);
    scan_release(&c->s);
    return status;
}

int inst_cart_verify(const InstCartLayout *layout, InstCartTypeId type, const uint8_t *native, size_t size,
                     InstCartCensus *census)
{
    InstCartCensus local = {0};
    Run run;
    if (!native || !size || !type_given(layout, type)) {
        snprintf(error_text, sizeof error_text, "verify needs a layout, a type inside it and bytes");
        errno = EINVAL;
        return -1;
    }
    if (run_open(&run, layout, true, nullptr, &local)) {
        run_close(&run);
        return -1;
    }
    const int status = node_verify(&run, type, native, size);
    run_close(&run);
    if (!status && census) census_add(census, &local);
    return status;
}

/* Native directories and streams. */

size_t inst_cart_section_count(const uint8_t *native, size_t size)
{
    if (!native || size < 8) return 0;
    const uint32_t n = get_le32(native);
    if ((size_t)n + 2 > size / 4) return 0;
    const uint32_t end = get_le32(native + 4 + 4 * (size_t)n);
    return end >= 4 * ((size_t)n + 2) && end <= size ? n : 0;
}

int inst_cart_section(const uint8_t *native, size_t size, uint32_t index, const uint8_t **bytes, size_t *length)
{
    const size_t n = inst_cart_section_count(native, size);
    if (!bytes || !length || index >= n) {
        errno = EILSEQ;
        return -1;
    }
    const uint32_t end = get_le32(native + 4 + 4 * (size_t)n);
    uint32_t pair[2];
    for (unsigned k = 0; k < 2; ++k) pair[k] = get_le32(native + 4 + 4 * ((size_t)index + k));
    if (pair[0] < 4 * (n + 2) || pair[0] > pair[1] || pair[1] > end) {
        errno = EILSEQ;
        return -1;
    }
    *bytes = native + pair[0];
    *length = pair[1] - pair[0];
    return 0;
}

size_t inst_cart_rnc_magic_count(const uint8_t *bytes, size_t size)
{
    size_t count = 0;
    if (!bytes) return 0;
    for (size_t i = 0; i + 4 <= size; ++i)
        if (bytes[i] == 'R' && rnc_magic_at(bytes + i)) ++count;
    return count;
}
