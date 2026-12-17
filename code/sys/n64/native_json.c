/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE 1 /* flock */
#endif
#include "native_json.h"
#include "n64c_afile.h"

#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

typedef struct {
    char *key;
    size_t length;
    NativeJson *value;
} Member;

struct NativeJson {
    NativeJsonType type;
    union {
        bool boolean;
        long long integer;
        unsigned long long whole;
        double number;
        struct {
            char *bytes;
            size_t length;
        } string;
        struct {
            NativeJson **items;
            size_t count, capacity;
        } array;
        struct {
            Member *members;
            size_t count, capacity;
        } object;
    } as;
};

/* ---- values ---- */
static NativeJson *Make(NativeJsonType type)
{
    NativeJson *value = calloc(1, sizeof *value);
    if (value)
        value->type = type;
    return value;
}

NativeJson *NativeJson_Null(void) { return Make(NATIVE_JSON_NULL); }
NativeJson *NativeJson_Array(void) { return Make(NATIVE_JSON_ARRAY); }
NativeJson *NativeJson_Object(void) { return Make(NATIVE_JSON_OBJECT); }

NativeJson *NativeJson_Bool(bool flag)
{
    NativeJson *value = Make(NATIVE_JSON_BOOL);
    if (value)
        value->as.boolean = flag;
    return value;
}

NativeJson *NativeJson_Integer(long long number)
{
    NativeJson *value = Make(NATIVE_JSON_INTEGER);
    if (value)
        value->as.integer = number;
    return value;
}

static NativeJson *Unsigned(unsigned long long number)
{
    NativeJson *value = Make(NATIVE_JSON_UNSIGNED);
    if (value)
        value->as.whole = number;
    return value;
}

NativeJson *NativeJson_Float(double number)
{
    NativeJson *value = Make(NATIVE_JSON_FLOAT);
    if (value)
        value->as.number = number;
    return value;
}

static char *CopyBytes(const char *bytes, size_t length)
{
    char *copy = malloc(length + 1);
    if (!copy)
        return NULL;
    if (length)
        memcpy(copy, bytes, length);
    copy[length] = '\0';
    return copy;
}

/* Takes bytes (malloc'd, NUL terminated after length). */
static NativeJson *TakeString(char *bytes, size_t length)
{
    NativeJson *value = Make(NATIVE_JSON_STRING);
    if (!value) {
        free(bytes);
        return NULL;
    }
    value->as.string.bytes = bytes;
    value->as.string.length = length;
    return value;
}

NativeJson *NativeJson_StringN(const char *text, size_t length)
{
    char *bytes = CopyBytes(text, length);
    return bytes ? TakeString(bytes, length) : NULL;
}

NativeJson *NativeJson_String(const char *text) { return NativeJson_StringN(text, strlen(text)); }

/* Frees a tree without recursion, so a deeply nested file read from the disk never runs out of stack. */
void NativeJson_Free(NativeJson *value)
{
    NativeJson **stack = NULL;
    size_t count = 0, capacity = 0;
    while (value) {
        if (value->type == NATIVE_JSON_STRING) {
            free(value->as.string.bytes);
        } else if (value->type == NATIVE_JSON_ARRAY || value->type == NATIVE_JSON_OBJECT) {
            const size_t children = value->type == NATIVE_JSON_ARRAY ? value->as.array.count : value->as.object.count;
            if (count + children > capacity) {
                size_t grown = capacity ? capacity : 16;
                while (grown < count + children)
                    grown *= 2;
                NativeJson **bigger = realloc(stack, grown * sizeof *bigger);
                if (bigger) {
                    stack = bigger;
                    capacity = grown;
                }
            }
            for (size_t i = 0; i < children; ++i) {
                NativeJson *child =
                    value->type == NATIVE_JSON_ARRAY ? value->as.array.items[i] : value->as.object.members[i].value;
                if (value->type == NATIVE_JSON_OBJECT)
                    free(value->as.object.members[i].key);
                if (count < capacity)
                    stack[count++] = child;
                else
                    NativeJson_Free(child); /* no memory for the stack: this one child recurses */
            }
            free(value->type == NATIVE_JSON_ARRAY ? (void *)value->as.array.items : (void *)value->as.object.members);
        }
        free(value);
        value = count ? stack[--count] : NULL;
    }
    free(stack);
}

NativeJsonType NativeJson_Type(const NativeJson *value) { return value ? value->type : NATIVE_JSON_NULL; }
bool NativeJson_IsNull(const NativeJson *value) { return NativeJson_Type(value) == NATIVE_JSON_NULL; }
bool NativeJson_IsBool(const NativeJson *value) { return NativeJson_Type(value) == NATIVE_JSON_BOOL; }
bool NativeJson_IsString(const NativeJson *value) { return NativeJson_Type(value) == NATIVE_JSON_STRING; }
bool NativeJson_IsArray(const NativeJson *value) { return NativeJson_Type(value) == NATIVE_JSON_ARRAY; }
bool NativeJson_IsObject(const NativeJson *value) { return NativeJson_Type(value) == NATIVE_JSON_OBJECT; }

bool NativeJson_IsInteger(const NativeJson *value)
{
    const NativeJsonType type = NativeJson_Type(value);
    return type == NATIVE_JSON_INTEGER || type == NATIVE_JSON_UNSIGNED;
}

bool NativeJson_IsNumber(const NativeJson *value)
{
    return NativeJson_IsInteger(value) || NativeJson_Type(value) == NATIVE_JSON_FLOAT;
}

bool NativeJson_GetBool(const NativeJson *value) { return NativeJson_IsBool(value) && value->as.boolean; }

long long NativeJson_GetInteger(const NativeJson *value)
{
    switch (NativeJson_Type(value)) {
    case NATIVE_JSON_INTEGER: return value->as.integer;
    case NATIVE_JSON_UNSIGNED: return (long long)value->as.whole;
    case NATIVE_JSON_FLOAT: return (long long)value->as.number;
    default: return 0;
    }
}

double NativeJson_GetNumber(const NativeJson *value)
{
    switch (NativeJson_Type(value)) {
    case NATIVE_JSON_INTEGER: return (double)value->as.integer;
    case NATIVE_JSON_UNSIGNED: return (double)value->as.whole;
    case NATIVE_JSON_FLOAT: return value->as.number;
    default: return 0;
    }
}

const char *NativeJson_GetString(const NativeJson *value, size_t *length)
{
    if (!NativeJson_IsString(value))
        return NULL;
    if (length)
        *length = value->as.string.length;
    return value->as.string.bytes;
}

size_t NativeJson_Size(const NativeJson *value)
{
    switch (NativeJson_Type(value)) {
    case NATIVE_JSON_ARRAY: return value->as.array.count;
    case NATIVE_JSON_OBJECT: return value->as.object.count;
    default: return 0;
    }
}

const char *NativeJson_KeyAt(const NativeJson *object, size_t index, size_t *length)
{
    if (!NativeJson_IsObject(object) || index >= object->as.object.count)
        return NULL;
    if (length)
        *length = object->as.object.members[index].length;
    return object->as.object.members[index].key;
}

NativeJson *NativeJson_At(const NativeJson *container, size_t index)
{
    if (NativeJson_IsArray(container))
        return index < container->as.array.count ? container->as.array.items[index] : NULL;
    if (NativeJson_IsObject(container))
        return index < container->as.object.count ? container->as.object.members[index].value : NULL;
    return NULL;
}

/* Keys order as std::string does: bytes as unsigned char, then the shorter first. */
static int CompareKeys(const char *a, size_t a_length, const char *b, size_t b_length)
{
    const int order = memcmp(a, b, a_length < b_length ? a_length : b_length);
    if (order)
        return order;
    return a_length < b_length ? -1 : a_length > b_length;
}

/* The index of key, or where it would go with *found false. */
static size_t Locate(const NativeJson *object, const char *key, size_t length, bool *found)
{
    size_t low = 0, high = object->as.object.count;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        const Member *member = &object->as.object.members[middle];
        const int order = CompareKeys(member->key, member->length, key, length);
        if (!order) {
            *found = true;
            return middle;
        }
        if (order < 0)
            low = middle + 1;
        else
            high = middle;
    }
    *found = false;
    return low;
}

NativeJson *NativeJson_MemberN(const NativeJson *object, const char *key, size_t length)
{
    if (!NativeJson_IsObject(object))
        return NULL;
    bool found;
    const size_t index = Locate(object, key, length, &found);
    return found ? object->as.object.members[index].value : NULL;
}

NativeJson *NativeJson_Member(const NativeJson *object, const char *key)
{
    return NativeJson_MemberN(object, key, strlen(key));
}

bool NativeJson_Contains(const NativeJson *object, const char *key)
{
    if (!NativeJson_IsObject(object))
        return false;
    bool found;
    (void)Locate(object, key, strlen(key), &found);
    return found;
}

/* Sets the member with key taken (malloc'd), freeing key and value on failure. */
static bool TakeMember(NativeJson *object, char *key, size_t length, NativeJson *value)
{
    if (!value || !NativeJson_IsObject(object)) {
        free(key);
        NativeJson_Free(value);
        return false;
    }
    bool found;
    const size_t index = Locate(object, key, length, &found);
    if (found) {
        free(key);
        NativeJson_Free(object->as.object.members[index].value);
        object->as.object.members[index].value = value;
        return true;
    }
    if (object->as.object.count == object->as.object.capacity) {
        const size_t grown = object->as.object.capacity ? object->as.object.capacity * 2 : 8;
        Member *bigger = realloc(object->as.object.members, grown * sizeof *bigger);
        if (!bigger) {
            free(key);
            NativeJson_Free(value);
            return false;
        }
        object->as.object.members = bigger;
        object->as.object.capacity = grown;
    }
    Member *slot = &object->as.object.members[index];
    memmove(slot + 1, slot, (object->as.object.count - index) * sizeof *slot);
    slot->key = key;
    slot->length = length;
    slot->value = value;
    ++object->as.object.count;
    return true;
}

bool NativeJson_SetN(NativeJson *object, const char *key, size_t length, NativeJson *value)
{
    char *copy = CopyBytes(key, length);
    if (!copy) {
        NativeJson_Free(value);
        return false;
    }
    return TakeMember(object, copy, length, value);
}

bool NativeJson_Set(NativeJson *object, const char *key, NativeJson *value)
{
    return NativeJson_SetN(object, key, strlen(key), value);
}

NativeJson *NativeJson_Section(NativeJson *document, const char *key)
{
    NativeJson *member = NativeJson_Member(document, key);
    if (NativeJson_IsObject(member))
        return member;
    if (!NativeJson_Set(document, key, NativeJson_Object()))
        return NULL;
    return NativeJson_Member(document, key);
}

void NativeJson_EraseAt(NativeJson *object, size_t index)
{
    if (!NativeJson_IsObject(object) || index >= object->as.object.count)
        return;
    Member *slot = &object->as.object.members[index];
    free(slot->key);
    NativeJson_Free(slot->value);
    memmove(slot, slot + 1, (object->as.object.count - index - 1) * sizeof *slot);
    --object->as.object.count;
}

void NativeJson_Erase(NativeJson *object, const char *key)
{
    if (!NativeJson_IsObject(object))
        return;
    bool found;
    const size_t index = Locate(object, key, strlen(key), &found);
    if (found)
        NativeJson_EraseAt(object, index);
}

bool NativeJson_Append(NativeJson *array, NativeJson *value)
{
    if (!value || !NativeJson_IsArray(array)) {
        NativeJson_Free(value);
        return false;
    }
    if (array->as.array.count == array->as.array.capacity) {
        const size_t grown = array->as.array.capacity ? array->as.array.capacity * 2 : 8;
        NativeJson **bigger = realloc(array->as.array.items, grown * sizeof *bigger);
        if (!bigger) {
            NativeJson_Free(value);
            return false;
        }
        array->as.array.items = bigger;
        array->as.array.capacity = grown;
    }
    array->as.array.items[array->as.array.count++] = value;
    return true;
}

NativeJson *NativeJson_Copy(const NativeJson *value)
{
    switch (NativeJson_Type(value)) {
    case NATIVE_JSON_NULL: return NativeJson_Null();
    case NATIVE_JSON_BOOL: return NativeJson_Bool(value->as.boolean);
    case NATIVE_JSON_INTEGER: return NativeJson_Integer(value->as.integer);
    case NATIVE_JSON_UNSIGNED: return Unsigned(value->as.whole);
    case NATIVE_JSON_FLOAT: return NativeJson_Float(value->as.number);
    case NATIVE_JSON_STRING: return NativeJson_StringN(value->as.string.bytes, value->as.string.length);
    case NATIVE_JSON_ARRAY: {
        NativeJson *copy = NativeJson_Array();
        for (size_t i = 0; copy && i < value->as.array.count; ++i)
            if (!NativeJson_Append(copy, NativeJson_Copy(value->as.array.items[i]))) {
                NativeJson_Free(copy);
                copy = NULL;
            }
        return copy;
    }
    case NATIVE_JSON_OBJECT: {
        NativeJson *copy = NativeJson_Object();
        for (size_t i = 0; copy && i < value->as.object.count; ++i) {
            const Member *member = &value->as.object.members[i];
            if (!NativeJson_SetN(copy, member->key, member->length, NativeJson_Copy(member->value))) {
                NativeJson_Free(copy);
                copy = NULL;
            }
        }
        return copy;
    }
    }
    return NULL;
}

bool NativeJson_Equal(const NativeJson *a, const NativeJson *b)
{
    const NativeJsonType ta = NativeJson_Type(a), tb = NativeJson_Type(b);
    if (NativeJson_IsNumber(a) && NativeJson_IsNumber(b)) {
        if (ta == NATIVE_JSON_FLOAT || tb == NATIVE_JSON_FLOAT)
            return NativeJson_GetNumber(a) == NativeJson_GetNumber(b);
        if (ta == tb)
            return ta == NATIVE_JSON_INTEGER ? a->as.integer == b->as.integer : a->as.whole == b->as.whole;
        return NativeJson_GetInteger(a) == NativeJson_GetInteger(b);
    }
    if (ta != tb)
        return false;
    switch (ta) {
    case NATIVE_JSON_NULL: return true;
    case NATIVE_JSON_BOOL: return a->as.boolean == b->as.boolean;
    case NATIVE_JSON_STRING:
        return a->as.string.length == b->as.string.length &&
               !memcmp(a->as.string.bytes, b->as.string.bytes, a->as.string.length);
    case NATIVE_JSON_ARRAY:
        if (a->as.array.count != b->as.array.count)
            return false;
        for (size_t i = 0; i < a->as.array.count; ++i)
            if (!NativeJson_Equal(a->as.array.items[i], b->as.array.items[i]))
                return false;
        return true;
    case NATIVE_JSON_OBJECT:
        if (a->as.object.count != b->as.object.count)
            return false;
        for (size_t i = 0; i < a->as.object.count; ++i) {
            const Member *x = &a->as.object.members[i], *y = &b->as.object.members[i];
            if (CompareKeys(x->key, x->length, y->key, y->length) || !NativeJson_Equal(x->value, y->value))
                return false;
        }
        return true;
    default: return false;
    }
}

/* ---- UTF-8 ---- */
/* The length of the well formed UTF-8 sequence at text (RFC 3629: no overlong form, no surrogate, nothing above
 * U+10FFFF), or 0. */
static size_t Utf8Sequence(const unsigned char *text, size_t available)
{
    const unsigned char lead = text[0];
    if (lead < 0x80)
        return 1;
    size_t length;
    unsigned char low = 0x80, high = 0xBF;
    if (lead >= 0xC2 && lead <= 0xDF) {
        length = 2;
    } else if (lead >= 0xE0 && lead <= 0xEF) {
        length = 3;
        if (lead == 0xE0)
            low = 0xA0;
        else if (lead == 0xED)
            high = 0x9F;
    } else if (lead >= 0xF0 && lead <= 0xF4) {
        length = 4;
        if (lead == 0xF0)
            low = 0x90;
        else if (lead == 0xF4)
            high = 0x8F;
    } else {
        return 0;
    }
    if (available < length || text[1] < low || text[1] > high)
        return 0;
    for (size_t i = 2; i < length; ++i)
        if (text[i] < 0x80 || text[i] > 0xBF)
            return 0;
    return length;
}

/* ---- the reader ---- */
typedef struct {
    const unsigned char *at, *end;
} Cursor;

typedef struct {
    char *data;
    size_t length, capacity;
    bool failed;
} Buffer;

static void Put(Buffer *buffer, const void *bytes, size_t length)
{
    if (buffer->failed)
        return;
    if (buffer->length + length + 1 > buffer->capacity) {
        size_t grown = buffer->capacity ? buffer->capacity : 64;
        while (grown < buffer->length + length + 1)
            grown *= 2;
        char *bigger = realloc(buffer->data, grown);
        if (!bigger) {
            buffer->failed = true;
            return;
        }
        buffer->data = bigger;
        buffer->capacity = grown;
    }
    if (length)
        memcpy(buffer->data + buffer->length, bytes, length);
    buffer->length += length;
    buffer->data[buffer->length] = '\0';
}

static void PutText(Buffer *buffer, const char *text) { Put(buffer, text, strlen(text)); }

static void PutChar(Buffer *buffer, char c) { Put(buffer, &c, 1); }

static void SkipSpace(Cursor *cursor)
{
    while (cursor->at < cursor->end &&
           (*cursor->at == ' ' || *cursor->at == '\t' || *cursor->at == '\n' || *cursor->at == '\r'))
        ++cursor->at;
}

static int HexDigit(unsigned char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

static bool Hex4(Cursor *cursor, unsigned *out)
{
    if (cursor->end - cursor->at < 4)
        return false;
    unsigned value = 0;
    for (int i = 0; i < 4; ++i) {
        const int digit = HexDigit(cursor->at[i]);
        if (digit < 0)
            return false;
        value = value * 16 + (unsigned)digit;
    }
    cursor->at += 4;
    *out = value;
    return true;
}

static void PutCodePoint(Buffer *buffer, unsigned code)
{
    char bytes[4];
    size_t length;
    if (code < 0x80) {
        bytes[0] = (char)code;
        length = 1;
    } else if (code < 0x800) {
        bytes[0] = (char)(0xC0 | (code >> 6));
        bytes[1] = (char)(0x80 | (code & 0x3F));
        length = 2;
    } else if (code < 0x10000) {
        bytes[0] = (char)(0xE0 | (code >> 12));
        bytes[1] = (char)(0x80 | ((code >> 6) & 0x3F));
        bytes[2] = (char)(0x80 | (code & 0x3F));
        length = 3;
    } else {
        bytes[0] = (char)(0xF0 | (code >> 18));
        bytes[1] = (char)(0x80 | ((code >> 12) & 0x3F));
        bytes[2] = (char)(0x80 | ((code >> 6) & 0x3F));
        bytes[3] = (char)(0x80 | (code & 0x3F));
        length = 4;
    }
    Put(buffer, bytes, length);
}

/* A string at the cursor (its opening quote next) into a malloc'd buffer. False on any error. */
static bool ReadString(Cursor *cursor, char **out, size_t *length)
{
    Buffer buffer = {0};
    PutText(&buffer, ""); /* an empty string still owns a buffer */
    ++cursor->at;
    for (;;) {
        if (cursor->at >= cursor->end)
            goto fail;
        const unsigned char c = *cursor->at;
        if (c == '"') {
            ++cursor->at;
            break;
        }
        if (c < 0x20)
            goto fail;
        if (c == '\\') {
            if (cursor->end - cursor->at < 2)
                goto fail;
            const unsigned char escape = cursor->at[1];
            cursor->at += 2;
            switch (escape) {
            case '"': PutChar(&buffer, '"'); break;
            case '\\': PutChar(&buffer, '\\'); break;
            case '/': PutChar(&buffer, '/'); break;
            case 'b': PutChar(&buffer, '\b'); break;
            case 'f': PutChar(&buffer, '\f'); break;
            case 'n': PutChar(&buffer, '\n'); break;
            case 'r': PutChar(&buffer, '\r'); break;
            case 't': PutChar(&buffer, '\t'); break;
            case 'u': {
                unsigned code;
                if (!Hex4(cursor, &code))
                    goto fail;
                if (code >= 0xD800 && code <= 0xDBFF) {
                    unsigned low;
                    if (cursor->end - cursor->at < 2 || cursor->at[0] != '\\' || cursor->at[1] != 'u')
                        goto fail;
                    cursor->at += 2;
                    if (!Hex4(cursor, &low) || low < 0xDC00 || low > 0xDFFF)
                        goto fail;
                    code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                } else if (code >= 0xDC00 && code <= 0xDFFF) {
                    goto fail;
                }
                PutCodePoint(&buffer, code);
                break;
            }
            default: goto fail;
            }
            continue;
        }
        const size_t sequence = Utf8Sequence(cursor->at, (size_t)(cursor->end - cursor->at));
        if (!sequence)
            goto fail;
        Put(&buffer, cursor->at, sequence);
        cursor->at += sequence;
    }
    if (buffer.failed)
        goto fail;
    *out = buffer.data;
    *length = buffer.length;
    return true;
fail:
    free(buffer.data);
    return false;
}

static bool IsDigit(const Cursor *cursor)
{
    return cursor->at < cursor->end && *cursor->at >= '0' && *cursor->at <= '9';
}

static NativeJson *ReadNumber(Cursor *cursor)
{
    const unsigned char *start = cursor->at;
    bool whole = true, negative = false;
    if (*cursor->at == '-') {
        negative = true;
        ++cursor->at;
    }
    if (!IsDigit(cursor))
        return NULL;
    if (*cursor->at == '0')
        ++cursor->at;
    else
        while (IsDigit(cursor))
            ++cursor->at;
    if (cursor->at < cursor->end && *cursor->at == '.') {
        whole = false;
        ++cursor->at;
        if (!IsDigit(cursor))
            return NULL;
        while (IsDigit(cursor))
            ++cursor->at;
    }
    if (cursor->at < cursor->end && (*cursor->at == 'e' || *cursor->at == 'E')) {
        whole = false;
        ++cursor->at;
        if (cursor->at < cursor->end && (*cursor->at == '+' || *cursor->at == '-'))
            ++cursor->at;
        if (!IsDigit(cursor))
            return NULL;
        while (IsDigit(cursor))
            ++cursor->at;
    }
    char *token = CopyBytes((const char *)start, (size_t)(cursor->at - start));
    if (!token)
        return NULL;
    NativeJson *value = NULL;
    if (whole) {
        errno = 0;
        if (negative) {
            const long long number = strtoll(token, NULL, 10);
            if (errno != ERANGE)
                value = NativeJson_Integer(number);
        } else {
            const unsigned long long number = strtoull(token, NULL, 10);
            if (errno != ERANGE)
                value = number <= (unsigned long long)LLONG_MAX ? NativeJson_Integer((long long)number)
                                                                 : Unsigned(number);
        }
        if (value) {
            free(token);
            return value;
        }
    }
    /* a fraction, an exponent or a whole number too large for 64 bits */
    const double number = strtod(token, NULL);
    free(token);
    return isfinite(number) ? NativeJson_Float(number) : NULL;
}

static bool Literal(Cursor *cursor, const char *word)
{
    const size_t length = strlen(word);
    if ((size_t)(cursor->end - cursor->at) < length || memcmp(cursor->at, word, length))
        return false;
    cursor->at += length;
    return true;
}

typedef struct {
    NativeJson *container;
    char *key; /* the member being read, objects only */
    size_t key_length;
} Frame;

/* Puts a finished value where it belongs: the root, the end of the open array or the pending member of the open
 * object. False (value freed) when memory is gone. */
static bool Attach(NativeJson **root, Frame *top, NativeJson *value)
{
    if (!top) {
        *root = value;
        return true;
    }
    if (top->container->type == NATIVE_JSON_ARRAY)
        return NativeJson_Append(top->container, value);
    char *key = top->key;
    top->key = NULL;
    return TakeMember(top->container, key, top->key_length, value);
}

/* The key of the next member and its colon. */
static bool ReadKey(Cursor *cursor, Frame *top)
{
    SkipSpace(cursor);
    if (cursor->at >= cursor->end || *cursor->at != '"' || !ReadString(cursor, &top->key, &top->key_length))
        return false;
    SkipSpace(cursor);
    if (cursor->at >= cursor->end || *cursor->at != ':')
        return false;
    ++cursor->at;
    return true;
}

/* An explicit stack, not recursion: any depth a 1 MiB file can hold is read. */
NativeJson *NativeJson_Parse(const char *text, size_t length)
{
    Cursor cursor = {(const unsigned char *)text, (const unsigned char *)text + length};
    if (length >= 3 && !memcmp(text, "\xEF\xBB\xBF", 3))
        cursor.at += 3;
    NativeJson *root = NULL;
    Frame *stack = NULL;
    size_t depth = 0, capacity = 0;
    bool ok = false;
    for (;;) {
        /* a value */
        SkipSpace(&cursor);
        if (cursor.at >= cursor.end)
            goto done;
        NativeJson *value;
        const unsigned char c = *cursor.at;
        bool opened = false;
        if (c == '{' || c == '[') {
            ++cursor.at;
            value = c == '{' ? NativeJson_Object() : NativeJson_Array();
            opened = true;
        } else if (c == '"') {
            char *bytes;
            size_t size;
            if (!ReadString(&cursor, &bytes, &size))
                goto done;
            value = TakeString(bytes, size);
        } else if (c == '-' || (c >= '0' && c <= '9')) {
            value = ReadNumber(&cursor);
        } else if (Literal(&cursor, "true")) {
            value = NativeJson_Bool(true);
        } else if (Literal(&cursor, "false")) {
            value = NativeJson_Bool(false);
        } else if (Literal(&cursor, "null")) {
            value = NativeJson_Null();
        } else {
            goto done;
        }
        if (!value || !Attach(&root, depth ? &stack[depth - 1] : NULL, value))
            goto done;
        if (opened) {
            SkipSpace(&cursor);
            const unsigned char close = c == '{' ? '}' : ']';
            if (cursor.at < cursor.end && *cursor.at == close) {
                ++cursor.at; /* an empty container is finished at once */
            } else {
                if (depth == capacity) {
                    const size_t grown = capacity ? capacity * 2 : 16;
                    Frame *bigger = realloc(stack, grown * sizeof *bigger);
                    if (!bigger)
                        goto done;
                    stack = bigger;
                    capacity = grown;
                }
                stack[depth++] = (Frame){value, NULL, 0};
                if (c == '{' && !ReadKey(&cursor, &stack[depth - 1]))
                    goto done;
                continue;
            }
        }
        /* after a value: the next member or item, or the end of open containers */
        for (;;) {
            if (!depth) {
                SkipSpace(&cursor);
                ok = cursor.at == cursor.end;
                goto done;
            }
            Frame *top = &stack[depth - 1];
            const bool object = top->container->type == NATIVE_JSON_OBJECT;
            SkipSpace(&cursor);
            if (cursor.at >= cursor.end)
                goto done;
            if (*cursor.at == ',') {
                ++cursor.at;
                if (object && !ReadKey(&cursor, top))
                    goto done;
                break;
            }
            if (*cursor.at != (object ? '}' : ']'))
                goto done;
            ++cursor.at;
            --depth;
        }
    }
done:
    for (size_t i = 0; i < depth; ++i)
        free(stack[i].key);
    free(stack);
    if (ok)
        return root;
    NativeJson_Free(root);
    return NULL;
}

/* ---- the writer ---- */
static void PutExponent(Buffer *buffer, int exponent)
{
    char text[16]; /* "e", a sign and up to 10 digits of an int */
    snprintf(text, sizeof text, "e%c%02d", exponent < 0 ? '-' : '+', exponent < 0 ? -exponent : exponent);
    PutText(buffer, text);
}

/* The shortest digits that read back as the same double, laid out as the settings files always had them: a whole value
 * keeps ".0", a decimal point is used from 1e-5 up to below 1e15, and an exponent has at least two digits. */
void NativeJson_FormatNumber(double value, char *out, size_t capacity)
{
    Buffer buffer = {0};
    if (!isfinite(value)) {
        PutText(&buffer, "null");
    } else {
        if (signbit(value)) {
            PutChar(&buffer, '-');
            value = -value;
        }
        if (value == 0) {
            PutText(&buffer, "0.0");
        } else {
            char scientific[40];
            for (int precision = 0; precision <= 17; ++precision) {
                snprintf(scientific, sizeof scientific, "%.*e", precision, value);
                if (strtod(scientific, NULL) == value)
                    break;
            }
            char digits[24];
            int k = 0;
            const char *c = scientific;
            for (; *c && *c != 'e' && k < (int)sizeof digits - 1; ++c)
                if (*c >= '0' && *c <= '9')
                    digits[k++] = *c;
            while (*c && *c != 'e')
                ++c;
            const int exponent = *c ? atoi(c + 1) : 0;
            while (k > 1 && digits[k - 1] == '0')
                --k;
            const int n = exponent + 1; /* the decimal point after n digits */
            if (k <= n && n <= 15) {
                Put(&buffer, digits, (size_t)k);
                for (int i = k; i < n; ++i)
                    PutChar(&buffer, '0');
                PutText(&buffer, ".0");
            } else if (0 < n && n <= 15) {
                Put(&buffer, digits, (size_t)n);
                PutChar(&buffer, '.');
                Put(&buffer, digits + n, (size_t)(k - n));
            } else if (-4 < n && n <= 0) {
                PutText(&buffer, "0.");
                for (int i = n; i < 0; ++i)
                    PutChar(&buffer, '0');
                Put(&buffer, digits, (size_t)k);
            } else {
                PutChar(&buffer, digits[0]);
                if (k > 1) {
                    PutChar(&buffer, '.');
                    Put(&buffer, digits + 1, (size_t)(k - 1));
                }
                PutExponent(&buffer, n - 1);
            }
        }
    }
    snprintf(out, capacity, "%s", buffer.failed || !buffer.data ? "null" : buffer.data);
    free(buffer.data);
}

/* False when the bytes are not valid UTF-8. */
static bool PutQuoted(Buffer *buffer, const char *text, size_t length)
{
    const unsigned char *bytes = (const unsigned char *)text;
    PutChar(buffer, '"');
    for (size_t i = 0; i < length;) {
        const unsigned char c = bytes[i];
        const char *escape = NULL;
        switch (c) {
        case '"': escape = "\\\""; break;
        case '\\': escape = "\\\\"; break;
        case '\b': escape = "\\b"; break;
        case '\f': escape = "\\f"; break;
        case '\n': escape = "\\n"; break;
        case '\r': escape = "\\r"; break;
        case '\t': escape = "\\t"; break;
        default: break;
        }
        if (escape) {
            PutText(buffer, escape);
            ++i;
        } else if (c < 0x20) {
            char code[8];
            snprintf(code, sizeof code, "\\u%04x", c);
            PutText(buffer, code);
            ++i;
        } else {
            const size_t sequence = Utf8Sequence(bytes + i, length - i);
            if (!sequence)
                return false;
            Put(buffer, bytes + i, sequence);
            i += sequence;
        }
    }
    PutChar(buffer, '"');
    return true;
}

static void PutIndent(Buffer *buffer, int indent, int level)
{
    PutChar(buffer, '\n');
    for (int i = 0; i < indent * level; ++i)
        PutChar(buffer, ' ');
}

static bool PutValue(Buffer *buffer, const NativeJson *value, int indent, int level)
{
    char text[40];
    switch (NativeJson_Type(value)) {
    case NATIVE_JSON_NULL: PutText(buffer, "null"); return true;
    case NATIVE_JSON_BOOL: PutText(buffer, value->as.boolean ? "true" : "false"); return true;
    case NATIVE_JSON_INTEGER: snprintf(text, sizeof text, "%lld", value->as.integer); PutText(buffer, text); return true;
    case NATIVE_JSON_UNSIGNED: snprintf(text, sizeof text, "%llu", value->as.whole); PutText(buffer, text); return true;
    case NATIVE_JSON_FLOAT: NativeJson_FormatNumber(value->as.number, text, sizeof text); PutText(buffer, text); return true;
    case NATIVE_JSON_STRING: return PutQuoted(buffer, value->as.string.bytes, value->as.string.length);
    case NATIVE_JSON_ARRAY:
    case NATIVE_JSON_OBJECT: {
        const bool object = value->type == NATIVE_JSON_OBJECT;
        const size_t count = object ? value->as.object.count : value->as.array.count;
        PutChar(buffer, object ? '{' : '[');
        for (size_t i = 0; i < count; ++i) {
            if (i)
                PutChar(buffer, ',');
            if (indent >= 0)
                PutIndent(buffer, indent, level + 1);
            if (object) {
                const Member *member = &value->as.object.members[i];
                if (!PutQuoted(buffer, member->key, member->length))
                    return false;
                PutText(buffer, indent >= 0 ? ": " : ":");
                if (!PutValue(buffer, member->value, indent, level + 1))
                    return false;
            } else if (!PutValue(buffer, value->as.array.items[i], indent, level + 1)) {
                return false;
            }
        }
        if (count && indent >= 0)
            PutIndent(buffer, indent, level);
        PutChar(buffer, object ? '}' : ']');
        return true;
    }
    }
    return false;
}

char *NativeJson_Dump(const NativeJson *value, int indent, size_t *length)
{
    Buffer buffer = {0};
    if (!PutValue(&buffer, value, indent, 0) || buffer.failed) {
        free(buffer.data);
        return NULL;
    }
    if (length)
        *length = buffer.length;
    return buffer.data;
}

/* ---- the files ---- */
void NativeJson_TextFree(NativeJsonText *text)
{
    if (!text)
        return;
    free(text->bytes);
    text->bytes = NULL;
    text->length = 0;
    text->present = false;
}

#ifdef _WIN32
#define SEPARATOR '\\'
static bool IsSeparator(char c) { return c == '/' || c == '\\'; }
#else
#define SEPARATOR '/'
static bool IsSeparator(char c) { return c == '/'; }
#endif

char *NativeJson_Join(const char *directory, const char *leaf)
{
    const size_t length = strlen(directory), leaf_length = strlen(leaf);
    const size_t separate = length && !IsSeparator(directory[length - 1]) ? 1 : 0;
    char *path = malloc(length + separate + leaf_length + 1);
    if (!path)
        return NULL;
    memcpy(path, directory, length);
    if (separate)
        path[length] = SEPARATOR;
    memcpy(path + length + separate, leaf, leaf_length + 1);
    return path;
}

#ifndef _WIN32
/* The start of the last component of path. */
static const char *Leaf(const char *path)
{
    const char *leaf = path;
    for (const char *c = path; *c; ++c)
        if (IsSeparator(*c))
            leaf = c + 1;
    return leaf;
}
#endif

#ifdef _WIN32
/* A UTF-8 path as the wide text Windows opens (malloc'd), NULL when it is not valid UTF-8. */
static wchar_t *Wide(const char *path)
{
    const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, NULL, 0);
    if (count <= 0)
        return NULL;
    wchar_t *wide = malloc((size_t)count * sizeof *wide);
    if (wide && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, count) != count) {
        free(wide);
        wide = NULL;
    }
    return wide;
}
#endif

/* The file as it is on the disk now. */
static NativeJsonRead ReadDisk(const char *path, NativeJsonText *text)
{
    text->bytes = NULL;
    text->length = 0;
    text->present = false;
    FILE *stream;
#ifdef _WIN32
    wchar_t *wide = Wide(path);
    if (!wide)
        return NATIVE_JSON_INVALID;
    const DWORD attributes = GetFileAttributesW(wide);
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        const DWORD error = GetLastError();
        free(wide);
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? NATIVE_JSON_MISSING
                                                                              : NATIVE_JSON_INVALID;
    }
    if (attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE)) {
        free(wide);
        return NATIVE_JSON_INVALID;
    }
    stream = _wfopen(wide, L"rb");
    free(wide);
#else
    struct stat status;
    if (lstat(path, &status) != 0)
        return errno == ENOENT || errno == ENOTDIR ? NATIVE_JSON_MISSING : NATIVE_JSON_INVALID;
    if (!S_ISREG(status.st_mode))
        return NATIVE_JSON_INVALID;
    stream = fopen(path, "rb");
#endif
    if (!stream)
        return NATIVE_JSON_INVALID;
    NativeJsonRead result = NATIVE_JSON_INVALID;
    long length = -1;
    if (fseek(stream, 0, SEEK_END) == 0)
        length = ftell(stream);
    if (length >= 0 && (unsigned long)length <= NATIVE_JSON_MAX_DOCUMENT_BYTES && fseek(stream, 0, SEEK_SET) == 0) {
        char *bytes = malloc((size_t)length + 1);
        if (bytes && fread(bytes, 1, (size_t)length, stream) == (size_t)length && fgetc(stream) == EOF) {
            bytes[length] = '\0';
            text->bytes = bytes;
            text->length = (size_t)length;
            text->present = true;
            result = NATIVE_JSON_READY;
        } else {
            free(bytes);
        }
    }
    fclose(stream);
    return result;
}

NativeJsonRead NativeJson_ReadText(const char *path, NativeJsonText *text)
{
    text->bytes = NULL;
    text->length = 0;
    text->present = false;
    void *queued = NULL;
    size_t length = 0;
    if (n64c_afile_peek(path, &queued, &length)) {
        char *bytes = CopyBytes(queued, length);
        free(queued);
        if (!bytes)
            return NATIVE_JSON_INVALID;
        text->bytes = bytes;
        text->length = length;
        text->present = true;
        return length > NATIVE_JSON_MAX_DOCUMENT_BYTES ? NATIVE_JSON_INVALID : NATIVE_JSON_READY;
    }
    return ReadDisk(path, text);
}

NativeJsonRead NativeJson_Read(const char *path, NativeJson **document, NativeJsonText *previous, int newest)
{
    *document = NativeJson_Object();
    if (previous)
        NativeJson_TextFree(previous);
    if (!*document)
        return NATIVE_JSON_INVALID;
    NativeJsonText text = {0};
    const NativeJsonRead result = NativeJson_ReadText(path, &text);
    if (result != NATIVE_JSON_READY) {
        NativeJson_TextFree(&text);
        return result;
    }
    if (memchr(text.bytes, '\0', text.length)) {
        NativeJson_TextFree(&text);
        return NATIVE_JSON_INVALID;
    }
    NativeJson *parsed = NativeJson_Parse(text.bytes, text.length);
    NativeJsonRead verdict = NATIVE_JSON_READY;
    const NativeJson *version = NativeJson_Member(parsed, "schema_version");
    if (!NativeJson_IsObject(parsed) || !NativeJson_IsInteger(version)) {
        verdict = NATIVE_JSON_INVALID;
    } else if (NativeJson_Type(version) == NATIVE_JSON_UNSIGNED || NativeJson_GetInteger(version) < NATIVE_JSON_SCHEMA_VERSION ||
               NativeJson_GetInteger(version) > newest) {
        verdict = NATIVE_JSON_UNSUPPORTED; /* an UNSIGNED version is above every schema */
    }
    if (verdict != NATIVE_JSON_READY) {
        NativeJson_Free(parsed);
        NativeJson_TextFree(&text);
        return verdict;
    }
    NativeJson_Free(*document);
    *document = parsed;
    if (previous)
        *previous = text;
    else
        NativeJson_TextFree(&text);
    return NATIVE_JSON_READY;
}

/* The file still holds what the save was made from: the same bytes, or no file when there was none. */
static bool Current(const char *path, const void *base, size_t base_length, bool has_base)
{
    NativeJsonText value = {0};
    const NativeJsonRead result = ReadDisk(path, &value);
    const bool current = has_base ? result == NATIVE_JSON_READY && value.length == base_length &&
                                        (!base_length || !memcmp(value.bytes, base, base_length))
                                  : result == NATIVE_JSON_MISSING;
    NativeJson_TextFree(&value);
    return current;
}

#ifdef _WIN32
static int WinErrorToErrno(DWORD error)
{
    switch (error) {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
        return ENOENT;
    case ERROR_ACCESS_DENIED:
    case ERROR_SHARING_VIOLATION:
    case ERROR_LOCK_VIOLATION:
        return EACCES;
    case ERROR_ALREADY_EXISTS:
    case ERROR_FILE_EXISTS:
        return EEXIST;
    case ERROR_DISK_FULL:
    case ERROR_HANDLE_DISK_FULL:
        return ENOSPC;
    case ERROR_DIRECTORY:
        return ENOTDIR;
    case ERROR_FILENAME_EXCED_RANGE:
        return ENAMETOOLONG;
    default:
        return EIO;
    }
}

/* Creates every missing parent folder of wide_path, leaving existing ones intact. */
static bool EnsureParentW(const wchar_t *wide_path)
{
    const wchar_t *slash = NULL;
    for (const wchar_t *p = wide_path; *p; ++p)
        if (*p == L'\\' || *p == L'/')
            slash = p;
    if (!slash)
        return true;
    size_t length = (size_t)(slash - wide_path);
    while (length > 1 && (wide_path[length - 1] == L'\\' || wide_path[length - 1] == L'/')) {
        if (length == 3 && wide_path[1] == L':')
            break;
        --length;
    }
    if (length == 0 || ((length == 2 || length == 3) && wide_path[1] == L':'))
        return true;
    wchar_t *dir = malloc((length + 1) * sizeof *dir);
    if (!dir) {
        errno = ENOMEM;
        return false;
    }
    memcpy(dir, wide_path, length * sizeof *dir);
    dir[length] = L'\0';
    DWORD attrs = GetFileAttributesW(dir);
    if (attrs != INVALID_FILE_ATTRIBUTES) {
        free(dir);
        if (attrs & FILE_ATTRIBUTE_DIRECTORY)
            return true;
        errno = ENOTDIR;
        return false;
    }
    size_t start = 1;
    if (length >= 3 && dir[1] == L':' && (dir[2] == L'\\' || dir[2] == L'/')) {
        start = 3;
    } else if (length >= 2 && (dir[0] == L'\\' || dir[0] == L'/') && (dir[1] == L'\\' || dir[1] == L'/')) {
        size_t seps = 0;
        start = 2;
        while (start < length && seps < 2) {
            if (dir[start] == L'\\' || dir[start] == L'/')
                ++seps;
            ++start;
        }
    }
    bool ok = true;
    for (size_t i = start; i < length; ++i) {
        if ((dir[i] != L'\\' && dir[i] != L'/') || dir[i - 1] == L'\\' || dir[i - 1] == L'/')
            continue;
        const wchar_t saved = dir[i];
        dir[i] = L'\0';
        const DWORD sub_attrs = GetFileAttributesW(dir);
        if (sub_attrs == INVALID_FILE_ATTRIBUTES) {
            if (!CreateDirectoryW(dir, NULL)) {
                const DWORD err = GetLastError();
                if (err != ERROR_ALREADY_EXISTS) {
                    errno = WinErrorToErrno(err);
                    ok = false;
                    break;
                }
            }
        } else if (!(sub_attrs & FILE_ATTRIBUTE_DIRECTORY)) {
            errno = ENOTDIR;
            ok = false;
            break;
        }
        dir[i] = saved;
    }
    if (ok && !CreateDirectoryW(dir, NULL)) {
        const DWORD err = GetLastError();
        if (err != ERROR_ALREADY_EXISTS) {
            errno = WinErrorToErrno(err);
            ok = false;
        }
    }
    if (ok) {
        attrs = GetFileAttributesW(dir);
        if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
            errno = attrs == INVALID_FILE_ATTRIBUTES ? WinErrorToErrno(GetLastError()) : ENOTDIR;
            ok = false;
        }
    }
    free(dir);
    return ok;
}

static bool Replace(const char *path, const char *temporary, const char *text, size_t length, const void *base,
                    size_t base_length, bool has_base)
{
    wchar_t *wide_path = Wide(path), *wide_temporary = Wide(temporary);
    bool replaced = false;
    if (!wide_path || !wide_temporary) {
        errno = EINVAL;
    } else if (length > MAXDWORD) {
        errno = EFBIG;
    } else if (EnsureParentW(wide_path)) {
        const HANDLE file = CreateFileW(wide_temporary, GENERIC_WRITE | DELETE, 0, NULL, CREATE_ALWAYS,
                                        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        if (file == INVALID_HANDLE_VALUE) {
            errno = WinErrorToErrno(GetLastError());
        } else {
            DWORD written = 0;
            const DWORD size = (DWORD)length;
            bool staged = Current(path, base, base_length, has_base);
            if (!staged) {
                errno = has_base && GetFileAttributesW(wide_path) == INVALID_FILE_ATTRIBUTES ? ENOENT : EIO;
            } else if (!WriteFile(file, text, size, &written, NULL) || written != size || !FlushFileBuffers(file)) {
                errno = WinErrorToErrno(GetLastError());
                staged = false;
            }
            if (!staged) {
                const int saved = errno;
                FILE_DISPOSITION_INFO discard = {TRUE};
                (void)SetFileInformationByHandle(file, FileDispositionInfo, &discard, sizeof discard);
                CloseHandle(file);
                errno = saved;
            } else if (!CloseHandle(file)) {
                errno = WinErrorToErrno(GetLastError());
                (void)DeleteFileW(wide_temporary);
            } else if (MoveFileExW(wide_temporary, wide_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                replaced = true;
            } else {
                const int saved = WinErrorToErrno(GetLastError());
                (void)DeleteFileW(wide_temporary);
                errno = saved;
            }
        }
    }
    free(wide_path);
    free(wide_temporary);
    return replaced;
}
#else
static bool Sync(int descriptor)
{
    int result;
    do {
        result = fsync(descriptor);
    } while (result < 0 && errno == EINTR);
    return result == 0;
}

static bool WriteAndSync(int descriptor, const char *text, size_t length)
{
    size_t offset = 0;
    while (offset < length) {
        const ssize_t count = write(descriptor, text + offset, length - offset);
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0)
            return false;
        offset += (size_t)count;
    }
    return Sync(descriptor);
}

/* The folder part of path ("." when it has none, "/" for a file at the root). */
static char *Parent(const char *path)
{
    const char *leaf = Leaf(path);
    size_t length = (size_t)(leaf - path);
    while (length > 1 && path[length - 1] == '/')
        --length;
    return length ? CopyBytes(path, length) : CopyBytes(".", 1);
}

/* Creates every missing folder in path, leaving existing ones intact. */
static bool EnsureDirectory(const char *path)
{
    if (!path[0] || !strcmp(path, ".") || !strcmp(path, "/"))
        return true;
    struct stat st;
    if (stat(path, &st) == 0) {
        if (S_ISDIR(st.st_mode))
            return true;
        errno = ENOTDIR;
        return false;
    }
    char *copy = CopyBytes(path, strlen(path));
    if (!copy) {
        errno = ENOMEM;
        return false;
    }
    bool ok = true;
    for (char *p = copy + 1; *p; ++p) {
        if (*p != '/' || p[-1] == '/')
            continue;
        *p = '\0';
        struct stat sub_st;
        if (stat(copy, &sub_st) != 0) {
            if (mkdir(copy, 0755) != 0 && errno != EEXIST) {
                ok = false;
                break;
            }
        } else if (!S_ISDIR(sub_st.st_mode)) {
            errno = ENOTDIR;
            ok = false;
            break;
        }
        *p = '/';
    }
    if (ok && mkdir(copy, 0755) != 0 && errno != EEXIST)
        ok = false;
    const int saved = errno;
    free(copy);
    if (!ok) {
        errno = saved;
        return false;
    }
    if (stat(path, &st) != 0)
        return false;
    if (!S_ISDIR(st.st_mode)) {
        errno = ENOTDIR;
        return false;
    }
    return true;
}

static bool Replace(const char *path, const char *temporary, const char *text, size_t length, const void *base,
                    size_t base_length, bool has_base)
{
    char *parent = Parent(path);
    if (!parent)
        return false;
    if (!EnsureDirectory(parent)) {
        free(parent);
        return false;
    }
    const int directory = open(parent, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    free(parent);
    if (directory < 0)
        return false;
    if (flock(directory, LOCK_EX | LOCK_NB) != 0 || !Current(path, base, base_length, has_base)) {
        close(directory);
        return false;
    }
    const char *leaf = Leaf(temporary);
    if (unlinkat(directory, leaf, 0) != 0 && errno != ENOENT) {
        close(directory);
        return false;
    }
    const int file = openat(directory, leaf, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    bool replaced = false;
    if (file >= 0) {
        const bool written = WriteAndSync(file, text, length);
        const bool closed = close(file) == 0;
        if (written && closed)
            replaced = renameat(directory, leaf, directory, Leaf(path)) == 0;
        if (replaced) {
            /* Replacement has committed. A later directory sync error cannot undo that rename. */
            if (!Sync(directory))
                fprintf(stderr, "Cannot sync the native save directory.\n");
        } else {
            (void)unlinkat(directory, leaf, 0);
        }
    }
    close(directory);
    return replaced;
}
#endif

/* The writer thread's commit: the same atomic replace as ever, run off the game and window threads. */
static int Commit(const char *path, const void *data, size_t length, const void *base, size_t base_length, int has_base)
{
    const size_t size = strlen(path) + sizeof ".tmp";
    char *staged = malloc(size);
    if (!staged) {
        errno = ENOMEM;
        return -1;
    }
    snprintf(staged, size, "%s.tmp", path);
    errno = 0;
    const bool replaced = Replace(path, staged, data, length, base, base_length, has_base > 0);
    free(staged);
    return replaced ? 0 : -1;
}

static N64cAFileJob *Submit(const char *path, const NativeJson *document, const NativeJsonText *previous)
{
    size_t length;
    char *text = NativeJson_Dump(document, 2, &length);
    if (!text)
        return NULL;
    N64cAFileJob *job = NULL;
    if (length + 1 <= NATIVE_JSON_MAX_DOCUMENT_BYTES) {
        char *line = realloc(text, length + 2);
        if (line) {
            text = line;
            text[length++] = '\n';
            text[length] = '\0';
            const bool base = previous && previous->present;
            job = n64c_afile_submit(path, text, length, base ? previous->bytes : NULL, base ? previous->length : 0,
                                    base ? 1 : 0, Commit);
        }
    }
    free(text);
    return job;
}

bool NativeJson_WriteAsync(const char *path, const NativeJson *document, const NativeJsonText *previous)
{
    N64cAFileJob *job = Submit(path, document, previous);
    n64c_afile_release(job);
    return job != NULL;
}

bool NativeJson_Write(const char *path, const NativeJson *document, const NativeJsonText *previous)
{
    N64cAFileJob *job = Submit(path, document, previous);
    if (!job)
        return false;
    const bool written = n64c_afile_wait(job) == 0;
    n64c_afile_release(job);
    return written;
}

bool NativeJson_Flush(void) { return n64c_afile_flush() == 0; }

void NativeJson_Shutdown(void) { n64c_afile_shutdown(); }
