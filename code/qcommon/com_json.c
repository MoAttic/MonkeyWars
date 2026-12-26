/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_json.h"

#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *key;
    size_t length;
    Com_Json *value;
} Member;

struct Com_Json {
    Com_JsonKind type;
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
            Com_Json **items;
            size_t count, capacity;
        } array;
        struct {
            Member *members;
            size_t count, capacity;
        } object;
    } as;
};

/* ---- values ---- */
static Com_Json *Make(Com_JsonKind type)
{
    Com_Json *value = calloc(1, sizeof *value);
    if (value)
        value->type = type;
    return value;
}

Com_Json *Com_JsonNull(void) { return Make(COM_JSON_NULL); }
Com_Json *Com_JsonArray(void) { return Make(COM_JSON_ARRAY); }
Com_Json *Com_JsonObject(void) { return Make(COM_JSON_OBJECT); }

Com_Json *Com_JsonBool(bool flag)
{
    Com_Json *value = Make(COM_JSON_BOOL);
    if (value)
        value->as.boolean = flag;
    return value;
}

Com_Json *Com_JsonInteger(long long number)
{
    Com_Json *value = Make(COM_JSON_INTEGER);
    if (value)
        value->as.integer = number;
    return value;
}

static Com_Json *Unsigned(unsigned long long number)
{
    Com_Json *value = Make(COM_JSON_UNSIGNED);
    if (value)
        value->as.whole = number;
    return value;
}

Com_Json *Com_JsonFloat(double number)
{
    Com_Json *value = Make(COM_JSON_FLOAT);
    if (value)
        value->as.number = number;
    return value;
}

static char *CopyBytes(const char *bytes, size_t length)
{
    if ((!bytes && length) || length == SIZE_MAX)
        return NULL;
    char *copy = malloc(length + 1);
    if (!copy)
        return NULL;
    if (length)
        memcpy(copy, bytes, length);
    copy[length] = '\0';
    return copy;
}

/* Takes bytes (malloc'd, NUL terminated after length). */
static Com_Json *TakeString(char *bytes, size_t length)
{
    Com_Json *value = Make(COM_JSON_STRING);
    if (!value) {
        free(bytes);
        return NULL;
    }
    value->as.string.bytes = bytes;
    value->as.string.length = length;
    return value;
}

Com_Json *Com_JsonStringN(const char *text, size_t length)
{
    char *bytes = CopyBytes(text, length);
    return bytes ? TakeString(bytes, length) : NULL;
}

Com_Json *Com_JsonString(const char *text) { return text ? Com_JsonStringN(text, strlen(text)) : NULL; }

/* Frees a tree without recursion, so a deeply nested file read from the disk never runs out of stack. */
void Com_JsonFree(Com_Json *value)
{
    Com_Json **stack = NULL;
    size_t count = 0, capacity = 0;
    while (value) {
        if (value->type == COM_JSON_STRING) {
            free(value->as.string.bytes);
        } else if (value->type == COM_JSON_ARRAY || value->type == COM_JSON_OBJECT) {
            const size_t children = value->type == COM_JSON_ARRAY ? value->as.array.count : value->as.object.count;
            if (count + children > capacity) {
                size_t grown = capacity ? capacity : 16;
                while (grown < count + children)
                    grown *= 2;
                Com_Json **bigger = (Com_Json **)realloc((void *)stack, grown * sizeof *bigger);
                if (bigger) {
                    stack = bigger;
                    capacity = grown;
                }
            }
            for (size_t i = 0; i < children; ++i) {
                Com_Json *child =
                    value->type == COM_JSON_ARRAY ? value->as.array.items[i] : value->as.object.members[i].value;
                if (value->type == COM_JSON_OBJECT)
                    free(value->as.object.members[i].key);
                if (count < capacity)
                    stack[count++] = child;
                else
                    Com_JsonFree(child); /* no memory for the stack: this one child recurses */
            }
            free(value->type == COM_JSON_ARRAY ? (void *)value->as.array.items : (void *)value->as.object.members);
        }
        free(value);
        value = count ? stack[--count] : NULL;
    }
    free((void *)stack);
}

Com_JsonKind Com_JsonType(const Com_Json *value) { return value ? value->type : COM_JSON_NULL; }
bool Com_JsonIsNull(const Com_Json *value) { return Com_JsonType(value) == COM_JSON_NULL; }
bool Com_JsonIsBool(const Com_Json *value) { return Com_JsonType(value) == COM_JSON_BOOL; }
bool Com_JsonIsString(const Com_Json *value) { return Com_JsonType(value) == COM_JSON_STRING; }
bool Com_JsonIsArray(const Com_Json *value) { return Com_JsonType(value) == COM_JSON_ARRAY; }
bool Com_JsonIsObject(const Com_Json *value) { return Com_JsonType(value) == COM_JSON_OBJECT; }

bool Com_JsonIsInteger(const Com_Json *value)
{
    const Com_JsonKind type = Com_JsonType(value);
    return type == COM_JSON_INTEGER || type == COM_JSON_UNSIGNED;
}

bool Com_JsonIsNumber(const Com_Json *value)
{
    return Com_JsonIsInteger(value) || Com_JsonType(value) == COM_JSON_FLOAT;
}

bool Com_JsonGetBool(const Com_Json *value) { return Com_JsonIsBool(value) && value->as.boolean; }

/* A double outside the long long range has no conversion, so it stops at the nearest end. */
static long long Truncate(double number)
{
    if (isnan(number))
        return 0;
    if (number >= 0x1p63)
        return LLONG_MAX;
    return number < -0x1p63 ? LLONG_MIN : (long long)number;
}

long long Com_JsonGetInteger(const Com_Json *value)
{
    switch (Com_JsonType(value)) {
    case COM_JSON_INTEGER: return value->as.integer;
    case COM_JSON_UNSIGNED: return (long long)value->as.whole;
    case COM_JSON_FLOAT: return Truncate(value->as.number);
    default: return 0;
    }
}

double Com_JsonGetNumber(const Com_Json *value)
{
    switch (Com_JsonType(value)) {
    case COM_JSON_INTEGER: return (double)value->as.integer;
    case COM_JSON_UNSIGNED: return (double)value->as.whole;
    case COM_JSON_FLOAT: return value->as.number;
    default: return 0;
    }
}

const char *Com_JsonGetString(const Com_Json *value, size_t *length)
{
    if (!Com_JsonIsString(value))
        return NULL;
    if (length)
        *length = value->as.string.length;
    return value->as.string.bytes;
}

size_t Com_JsonSize(const Com_Json *value)
{
    switch (Com_JsonType(value)) {
    case COM_JSON_ARRAY: return value->as.array.count;
    case COM_JSON_OBJECT: return value->as.object.count;
    default: return 0;
    }
}

const char *Com_JsonKeyAt(const Com_Json *object, size_t index, size_t *length)
{
    if (!Com_JsonIsObject(object) || index >= object->as.object.count)
        return NULL;
    if (length)
        *length = object->as.object.members[index].length;
    return object->as.object.members[index].key;
}

Com_Json *Com_JsonAt(const Com_Json *container, size_t index)
{
    if (Com_JsonIsArray(container))
        return index < container->as.array.count ? container->as.array.items[index] : NULL;
    if (Com_JsonIsObject(container))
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
static size_t Locate(const Com_Json *object, const char *key, size_t length, bool *found)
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

Com_Json *Com_JsonMemberN(const Com_Json *object, const char *key, size_t length)
{
    if (!Com_JsonIsObject(object) || !key)
        return NULL;
    bool found;
    const size_t index = Locate(object, key, length, &found);
    return found ? object->as.object.members[index].value : NULL;
}

Com_Json *Com_JsonMember(const Com_Json *object, const char *key)
{
    return key ? Com_JsonMemberN(object, key, strlen(key)) : NULL;
}

bool Com_JsonContains(const Com_Json *object, const char *key)
{
    if (!Com_JsonIsObject(object) || !key)
        return false;
    bool found;
    (void)Locate(object, key, strlen(key), &found);
    return found;
}

/* Sets the member with key taken (malloc'd), freeing key and value on failure. */
static bool TakeMember(Com_Json *object, char *key, size_t length, Com_Json *value)
{
    if (!value || !Com_JsonIsObject(object)) {
        free(key);
        Com_JsonFree(value);
        return false;
    }
    bool found;
    const size_t index = Locate(object, key, length, &found);
    if (found) {
        free(key);
        if (object->as.object.members[index].value == value)
            return true; /* the member set to itself: freeing it first would leave it dangling */
        Com_JsonFree(object->as.object.members[index].value);
        object->as.object.members[index].value = value;
        return true;
    }
    if (object->as.object.count == object->as.object.capacity) {
        const size_t grown = object->as.object.capacity ? object->as.object.capacity * 2 : 8;
        Member *bigger = realloc(object->as.object.members, grown * sizeof *bigger);
        if (!bigger) {
            free(key);
            Com_JsonFree(value);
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

bool Com_JsonSetN(Com_Json *object, const char *key, size_t length, Com_Json *value)
{
    char *copy = key ? CopyBytes(key, length) : NULL;
    if (!copy) {
        Com_JsonFree(value);
        return false;
    }
    return TakeMember(object, copy, length, value);
}

bool Com_JsonSet(Com_Json *object, const char *key, Com_Json *value)
{
    return Com_JsonSetN(object, key, key ? strlen(key) : 0, value);
}

Com_Json *Com_JsonSection(Com_Json *document, const char *key)
{
    Com_Json *member = Com_JsonMember(document, key);
    if (Com_JsonIsObject(member))
        return member;
    if (!Com_JsonSet(document, key, Com_JsonObject()))
        return NULL;
    return Com_JsonMember(document, key);
}

void Com_JsonEraseAt(Com_Json *object, size_t index)
{
    if (!Com_JsonIsObject(object) || index >= object->as.object.count)
        return;
    Member *slot = &object->as.object.members[index];
    free(slot->key);
    Com_JsonFree(slot->value);
    memmove(slot, slot + 1, (object->as.object.count - index - 1) * sizeof *slot);
    --object->as.object.count;
}

void Com_JsonErase(Com_Json *object, const char *key)
{
    if (!Com_JsonIsObject(object) || !key)
        return;
    bool found;
    const size_t index = Locate(object, key, strlen(key), &found);
    if (found)
        Com_JsonEraseAt(object, index);
}

bool Com_JsonAppend(Com_Json *array, Com_Json *value)
{
    if (!value || !Com_JsonIsArray(array)) {
        Com_JsonFree(value);
        return false;
    }
    if (array->as.array.count == array->as.array.capacity) {
        const size_t grown = array->as.array.capacity ? array->as.array.capacity * 2 : 8;
        Com_Json **bigger = (Com_Json **)realloc((void *)array->as.array.items, grown * sizeof *bigger);
        if (!bigger) {
            Com_JsonFree(value);
            return false;
        }
        array->as.array.items = bigger;
        array->as.array.capacity = grown;
    }
    array->as.array.items[array->as.array.count++] = value;
    return true;
}

/* level is the number of containers around value, which bounds the recursion. */
static Com_Json *CopyAt(const Com_Json *value, int level)
{
    if (level >= COM_JSON_MAX_DEPTH && (Com_JsonIsArray(value) || Com_JsonIsObject(value)))
        return NULL;
    switch (Com_JsonType(value)) {
    case COM_JSON_NULL: return Com_JsonNull();
    case COM_JSON_BOOL: return Com_JsonBool(value->as.boolean);
    case COM_JSON_INTEGER: return Com_JsonInteger(value->as.integer);
    case COM_JSON_UNSIGNED: return Unsigned(value->as.whole);
    case COM_JSON_FLOAT: return Com_JsonFloat(value->as.number);
    case COM_JSON_STRING: return Com_JsonStringN(value->as.string.bytes, value->as.string.length);
    case COM_JSON_ARRAY: {
        Com_Json *copy = Com_JsonArray();
        for (size_t i = 0; copy && i < value->as.array.count; ++i)
            if (!Com_JsonAppend(copy, CopyAt(value->as.array.items[i], level + 1))) {
                Com_JsonFree(copy);
                copy = NULL;
            }
        return copy;
    }
    case COM_JSON_OBJECT: {
        Com_Json *copy = Com_JsonObject();
        for (size_t i = 0; copy && i < value->as.object.count; ++i) {
            const Member *member = &value->as.object.members[i];
            if (!Com_JsonSetN(copy, member->key, member->length, CopyAt(member->value, level + 1))) {
                Com_JsonFree(copy);
                copy = NULL;
            }
        }
        return copy;
    }
    }
    return NULL;
}

Com_Json *Com_JsonCopy(const Com_Json *value) { return CopyAt(value, 0); }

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
    if (length >= SIZE_MAX - buffer->length) {
        buffer->failed = true;
        return;
    }
    if (buffer->length + length + 1 > buffer->capacity) {
        size_t grown = buffer->capacity ? buffer->capacity : 64;
        while (grown < buffer->length + length + 1)
            grown = grown > SIZE_MAX / 2 ? SIZE_MAX : grown * 2;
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
        bytes[0] = (char)(0xC0U | (code >> 6U));
        bytes[1] = (char)(0x80U | (code & 0x3FU));
        length = 2;
    } else if (code < 0x10000) {
        bytes[0] = (char)(0xE0U | (code >> 12U));
        bytes[1] = (char)(0x80U | ((code >> 6U) & 0x3FU));
        bytes[2] = (char)(0x80U | (code & 0x3FU));
        length = 3;
    } else {
        bytes[0] = (char)(0xF0U | (code >> 18U));
        bytes[1] = (char)(0x80U | ((code >> 12U) & 0x3FU));
        bytes[2] = (char)(0x80U | ((code >> 6U) & 0x3FU));
        bytes[3] = (char)(0x80U | (code & 0x3FU));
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
                    code = 0x10000U + ((code - 0xD800U) << 10U) + (low - 0xDC00U);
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

static Com_Json *ReadNumber(Cursor *cursor)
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
    Com_Json *value = NULL;
    if (whole) {
        errno = 0;
        if (negative) {
            const long long number = strtoll(token, NULL, 10);
            if (errno != ERANGE)
                value = Com_JsonInteger(number);
        } else {
            const unsigned long long number = strtoull(token, NULL, 10);
            if (errno != ERANGE)
                value = number <= (unsigned long long)LLONG_MAX ? Com_JsonInteger((long long)number)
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
    return isfinite(number) ? Com_JsonFloat(number) : NULL;
}

static bool Literal(Cursor *cursor, const char *word)
{
    const size_t length = strlen(word);
    if ((size_t)(cursor->end - cursor->at) < length || memcmp(cursor->at, word, length) != 0)
        return false;
    cursor->at += length;
    return true;
}

typedef struct {
    Com_Json *container;
    char *key; /* the member being read, objects only */
    size_t key_length;
} Frame;

/* Puts a finished value where it belongs: the root, the end of the open array or the pending member of the open
 * object. False (value freed) when memory is gone. */
static bool Attach(Com_Json **root, Frame *top, Com_Json *value)
{
    if (!top) {
        *root = value;
        return true;
    }
    if (top->container->type == COM_JSON_ARRAY)
        return Com_JsonAppend(top->container, value);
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

/* An explicit stack, so a hostile file cannot exhaust the call stack. Nesting past COM_JSON_MAX_DEPTH is refused,
 * which keeps every parsed tree within what the writer and the copy accept. */
Com_Json *Com_JsonParse(const char *text, size_t length)
{
    if (!text)
        return NULL;
    Cursor cursor = {(const unsigned char *)text, (const unsigned char *)text + length};
    if (length >= 3 && !memcmp(text, "\xEF\xBB\xBF", 3))
        cursor.at += 3;
    Com_Json *root = NULL;
    Frame *stack = NULL;
    size_t depth = 0, capacity = 0;
    bool ok = false;
    for (;;) {
        /* a value */
        SkipSpace(&cursor);
        if (cursor.at >= cursor.end)
            goto done;
        Com_Json *value;
        const unsigned char c = *cursor.at;
        bool opened = false;
        if (c == '{' || c == '[') {
            if (depth == COM_JSON_MAX_DEPTH)
                goto done;
            ++cursor.at;
            value = c == '{' ? Com_JsonObject() : Com_JsonArray();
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
            value = Com_JsonBool(true);
        } else if (Literal(&cursor, "false")) {
            value = Com_JsonBool(false);
        } else if (Literal(&cursor, "null")) {
            value = Com_JsonNull();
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
            const bool object = top->container->type == COM_JSON_OBJECT;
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
    Com_JsonFree(root);
    return NULL;
}

/* ---- the writer ---- */
static void PutExponent(Buffer *buffer, int exponent)
{
    char text[16]; /* "e", a sign and up to 10 digits of an int */
    const char sign = exponent < 0 ? '-' : '+';
    const int magnitude = exponent < 0 ? -exponent : exponent;
    (void)snprintf(text, sizeof text, "e%c%02d", sign, magnitude);
    PutText(buffer, text);
}

/* The shortest digits that read back as the same double, laid out as the settings files always had them: a whole value
 * keeps ".0", a decimal point is used from 1e-4 up to below 1e15, and an exponent has at least two digits. */
void Com_JsonFormatNumber(double value, char *out, size_t capacity)
{
    if (!out || !capacity)
        return;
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
                (void)snprintf(scientific, sizeof scientific, "%.*e", precision, value);
                if (strtod(scientific, NULL) == value)
                    break;
            }
            char digits[24] = {'0'};
            int k = 0;
            const char *c = scientific;
            for (; *c && *c != 'e' && k < (int)sizeof digits - 1; ++c)
                if (*c >= '0' && *c <= '9')
                    digits[k++] = *c;
            while (*c && *c != 'e')
                ++c;
            const int exponent = *c ? (int)strtol(c + 1, NULL, 10) : 0;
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
    (void)snprintf(out, capacity, "%s", buffer.failed || !buffer.data ? "null" : buffer.data);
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
            (void)snprintf(code, sizeof code, "\\u%04x", c);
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
    for (int i = 0; i < indent * level; ++i) /* both are bounded, the product fits */
        PutChar(buffer, ' ');
}

static bool PutValue(Buffer *buffer, const Com_Json *value, int indent, int level)
{
    char text[40];
    switch (Com_JsonType(value)) {
    case COM_JSON_NULL: PutText(buffer, "null"); return true;
    case COM_JSON_BOOL: PutText(buffer, value->as.boolean ? "true" : "false"); return true;
    case COM_JSON_INTEGER:
        (void)snprintf(text, sizeof text, "%lld", value->as.integer);
        PutText(buffer, text);
        return true;
    case COM_JSON_UNSIGNED:
        (void)snprintf(text, sizeof text, "%llu", value->as.whole);
        PutText(buffer, text);
        return true;
    case COM_JSON_FLOAT: Com_JsonFormatNumber(value->as.number, text, sizeof text); PutText(buffer, text); return true;
    case COM_JSON_STRING: return PutQuoted(buffer, value->as.string.bytes, value->as.string.length);
    case COM_JSON_ARRAY:
    case COM_JSON_OBJECT: {
        if (level >= COM_JSON_MAX_DEPTH)
            return false;
        const bool object = value->type == COM_JSON_OBJECT;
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

char *Com_JsonDump(const Com_Json *value, int indent, size_t *length)
{
    if (indent > COM_JSON_MAX_INDENT)
        return NULL;
    Buffer buffer = {0};
    if (!PutValue(&buffer, value, indent, 0) || buffer.failed) {
        free(buffer.data);
        return NULL;
    }
    if (length)
        *length = buffer.length;
    return buffer.data;
}

/* ---- the path join ---- */
#ifdef _WIN32
#define SEPARATOR '\\'
static bool IsSeparator(char c) { return c == '/' || c == '\\'; }
#else
#define SEPARATOR '/'
static bool IsSeparator(char c) { return c == '/'; }
#endif

char *Com_JsonJoin(const char *directory, const char *leaf)
{
    if (!directory || !leaf)
        return NULL;
    const size_t length = strlen(directory), leaf_length = strlen(leaf);
    const size_t separate = length && !IsSeparator(directory[length - 1]) ? 1 : 0;
    char *path = malloc(length + separate + leaf_length + 1);
    if (!path)
        return NULL;
    memcpy(path, directory, length + 1); /* the separator or the leaf then overwrites the terminator */
    if (separate)
        path[length] = SEPARATOR;
    memcpy(path + length + separate, leaf, leaf_length + 1);
    return path;
}
