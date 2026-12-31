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
    const bool absent = !bytes && length;
    if (absent || length == SIZE_MAX)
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

/* The values that wait to be freed. */
typedef struct {
    Com_Json **items;
    size_t count, capacity;
} FreeStack;

/* Makes room for more values. Without memory the stack stays as it is. */
static void ReserveFree(FreeStack *stack, size_t more)
{
    if (stack->count + more <= stack->capacity)
        return;
    size_t grown = stack->capacity ? stack->capacity : 16;
    while (grown < stack->count + more)
        grown *= 2;
    Com_Json **bigger = (Com_Json **)realloc((void *)stack->items, grown * sizeof *bigger);
    if (bigger) {
        stack->items = bigger;
        stack->capacity = grown;
    }
}

/* Frees what a container owns but its children, which go on the stack. */
static void FreeContainer(Com_Json *value, FreeStack *stack)
{
    const bool object = value->type == COM_JSON_OBJECT;
    const size_t children = Com_JsonSize(value);
    ReserveFree(stack, children);
    for (size_t i = 0; i < children; ++i) {
        Com_Json *child = Com_JsonAt(value, i);
        if (object)
            free(value->as.object.members[i].key);
        if (stack->count < stack->capacity)
            stack->items[stack->count++] = child;
        else
            Com_JsonFree(child); /* no memory for the stack: this one child recurses */
    }
    free(object ? (void *)value->as.object.members : (void *)value->as.array.items);
}

/* Frees a tree without recursion, so a deeply nested file read from the disk never runs out of stack. */
void Com_JsonFree(Com_Json *value)
{
    FreeStack stack = {0};
    while (value) {
        if (value->type == COM_JSON_STRING)
            free(value->as.string.bytes);
        else if (value->type == COM_JSON_ARRAY || value->type == COM_JSON_OBJECT)
            FreeContainer(value, &stack);
        free(value);
        value = stack.count ? stack.items[--stack.count] : NULL;
    }
    free((void *)stack.items);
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
    case COM_JSON_NULL:
    case COM_JSON_BOOL:
    case COM_JSON_STRING:
    case COM_JSON_ARRAY:
    case COM_JSON_OBJECT:
    default: return 0;
    }
}

double Com_JsonGetNumber(const Com_Json *value)
{
    switch (Com_JsonType(value)) {
    case COM_JSON_INTEGER: return (double)value->as.integer;
    case COM_JSON_UNSIGNED: return (double)value->as.whole;
    case COM_JSON_FLOAT: return value->as.number;
    case COM_JSON_NULL:
    case COM_JSON_BOOL:
    case COM_JSON_STRING:
    case COM_JSON_ARRAY:
    case COM_JSON_OBJECT:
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
    case COM_JSON_NULL:
    case COM_JSON_BOOL:
    case COM_JSON_INTEGER:
    case COM_JSON_UNSIGNED:
    case COM_JSON_FLOAT:
    case COM_JSON_STRING:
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
    if (found && object->as.object.members) {
        free(key);
        if (object->as.object.members[index].value == value)
            return true; /* the member set to itself: freeing it first would leave it dangling */
        Com_JsonFree(object->as.object.members[index].value);
        object->as.object.members[index].value = value;
        return true;
    }
    if (!object->as.object.members || object->as.object.count == object->as.object.capacity) {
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

static Com_Json *CopyAt(const Com_Json *value, int level);

/* Copies an array and its items. */
static Com_Json *CopyArray(const Com_Json *value, int level)
{
    Com_Json *copy = Com_JsonArray();
    for (size_t i = 0; copy && i < value->as.array.count; ++i)
        if (!Com_JsonAppend(copy, CopyAt(value->as.array.items[i], level + 1))) {
            Com_JsonFree(copy);
            copy = NULL;
        }
    return copy;
}

/* Copies an object and its members. */
static Com_Json *CopyObject(const Com_Json *value, int level)
{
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

/* level is the number of containers around value, which bounds the recursion. */
static Com_Json *CopyAt(const Com_Json *value, int level)
{
    switch (Com_JsonType(value)) {
    case COM_JSON_NULL: return Com_JsonNull();
    case COM_JSON_BOOL: return Com_JsonBool(value->as.boolean);
    case COM_JSON_INTEGER: return Com_JsonInteger(value->as.integer);
    case COM_JSON_UNSIGNED: return Unsigned(value->as.whole);
    case COM_JSON_FLOAT: return Com_JsonFloat(value->as.number);
    case COM_JSON_STRING: return Com_JsonStringN(value->as.string.bytes, value->as.string.length);
    case COM_JSON_ARRAY: return level < COM_JSON_MAX_DEPTH ? CopyArray(value, level) : NULL;
    case COM_JSON_OBJECT: return level < COM_JSON_MAX_DEPTH ? CopyObject(value, level) : NULL;
    }
    return NULL;
}

Com_Json *Com_JsonCopy(const Com_Json *value) { return CopyAt(value, 0); }

/* ---- UTF-8 ---- */
/* The length of the well formed UTF-8 sequence at text (RFC 3629: no overlong form, no surrogate, nothing above
 * U+10FFFF), or 0. */
static size_t Utf8Sequence(const unsigned char *text, size_t available)
{
    /* The lead bytes of each form, its length and the range of its second byte. */
    static const struct {
        unsigned char first, last, length, low, high;
    } forms[] = {{0xC2, 0xDF, 2, 0x80, 0xBF}, {0xE0, 0xE0, 3, 0xA0, 0xBF}, {0xE1, 0xEC, 3, 0x80, 0xBF},
                 {0xED, 0xED, 3, 0x80, 0x9F}, {0xEE, 0xEF, 3, 0x80, 0xBF}, {0xF0, 0xF0, 4, 0x90, 0xBF},
                 {0xF1, 0xF3, 4, 0x80, 0xBF}, {0xF4, 0xF4, 4, 0x80, 0x8F}};
    const unsigned char lead = text[0];
    if (lead < 0x80)
        return 1;
    size_t form = 0;
    while (form < sizeof forms / sizeof *forms && lead > forms[form].last)
        ++form;
    if (form == sizeof forms / sizeof *forms || lead < forms[form].first)
        return 0;
    const size_t length = forms[form].length;
    if (available < length || text[1] < forms[form].low || text[1] > forms[form].high)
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
        while (grown < buffer->length + length + 1) {
            if (grown > SIZE_MAX / 2) {
                buffer->failed = true; /* no such block can be had */
                return;
            }
            grown *= 2;
        }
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

/* Puts what snprintf wrote to text. A negative count of it fails the buffer. */
static void PutPrinted(Buffer *buffer, const char *text, int written)
{
    if (written < 0)
        buffer->failed = true;
    else
        PutText(buffer, text);
}

static bool IsSpace(unsigned char c)
{
    const bool blank = c == ' ' || c == '\t';
    return blank || c == '\n' || c == '\r';
}

static void SkipSpace(Cursor *cursor)
{
    while (cursor->at < cursor->end && IsSpace(*cursor->at))
        ++cursor->at;
}

/* Steps over the byte c. False when another one or the end stands there. */
static bool Take(Cursor *cursor, char c)
{
    if (cursor->at >= cursor->end || *cursor->at != (unsigned char)c)
        return false;
    ++cursor->at;
    return true;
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

/* The code point after \u, which a surrogate pair writes in two parts. */
static bool ReadUnicode(Cursor *cursor, Buffer *buffer)
{
    unsigned code, low;
    if (!Hex4(cursor, &code))
        return false;
    if (code >= 0xDC00 && code <= 0xDFFF)
        return false;
    if (code >= 0xD800 && code <= 0xDBFF) {
        if (!Take(cursor, '\\') || !Take(cursor, 'u'))
            return false;
        if (!Hex4(cursor, &low) || low < 0xDC00 || low > 0xDFFF)
            return false;
        code = 0x10000U + ((code - 0xD800U) << 10U) + (low - 0xDC00U);
    }
    PutCodePoint(buffer, code);
    return true;
}

/* The letter of an escape and what follows it. */
static bool ReadEscape(Cursor *cursor, Buffer *buffer)
{
    static const char letters[] = {'"', '\\', '/', 'b', 'f', 'n', 'r', 't'};
    static const char meanings[] = {'"', '\\', '/', '\b', '\f', '\n', '\r', '\t'};
    if (Take(cursor, 'u'))
        return ReadUnicode(cursor, buffer);
    for (size_t i = 0; i < sizeof letters; ++i)
        if (Take(cursor, letters[i])) {
            PutChar(buffer, meanings[i]);
            return true;
        }
    return false;
}

/* The characters of a string up to its closing quote, which is taken too. */
static bool ReadCharacters(Cursor *cursor, Buffer *buffer)
{
    while (!Take(cursor, '"')) {
        if (Take(cursor, '\\')) {
            if (!ReadEscape(cursor, buffer))
                return false;
            continue;
        }
        if (cursor->at >= cursor->end || *cursor->at < 0x20)
            return false;
        const size_t sequence = Utf8Sequence(cursor->at, (size_t)(cursor->end - cursor->at));
        if (!sequence)
            return false;
        Put(buffer, cursor->at, sequence);
        cursor->at += sequence;
    }
    return !buffer->failed;
}

/* A string at the cursor (its opening quote next) into a malloc'd buffer. False on any error. */
static bool ReadString(Cursor *cursor, char **out, size_t *length)
{
    Buffer buffer = {0};
    PutText(&buffer, ""); /* an empty string still owns a buffer */
    ++cursor->at;
    if (!ReadCharacters(cursor, &buffer)) {
        free(buffer.data);
        return false;
    }
    *out = buffer.data;
    *length = buffer.length;
    return true;
}

static bool IsDigit(const Cursor *cursor)
{
    return cursor->at < cursor->end && *cursor->at >= '0' && *cursor->at <= '9';
}

/* Steps over one digit or more. */
static bool TakeDigits(Cursor *cursor)
{
    if (!IsDigit(cursor))
        return false;
    while (IsDigit(cursor))
        ++cursor->at;
    return true;
}

/* Steps over a number and tells whether it has no fraction and no exponent. */
static bool TakeNumber(Cursor *cursor, bool *whole)
{
    *whole = true;
    (void)Take(cursor, '-');
    if (!Take(cursor, '0') && !TakeDigits(cursor))
        return false;
    if (Take(cursor, '.')) {
        *whole = false;
        if (!TakeDigits(cursor))
            return false;
    }
    if (Take(cursor, 'e') || Take(cursor, 'E')) {
        *whole = false;
        if (!Take(cursor, '+'))
            (void)Take(cursor, '-');
        return TakeDigits(cursor);
    }
    return true;
}

/* The value of a whole number. NULL for one that 64 bits do not hold. */
static Com_Json *WholeNumber(const char *token)
{
    errno = 0;
    if (token[0] == '-') {
        const long long number = strtoll(token, NULL, 10);
        return errno != ERANGE ? Com_JsonInteger(number) : NULL;
    }
    const unsigned long long number = strtoull(token, NULL, 10);
    if (errno == ERANGE)
        return NULL;
    return number <= (unsigned long long)LLONG_MAX ? Com_JsonInteger((long long)number) : Unsigned(number);
}

static Com_Json *ReadNumber(Cursor *cursor)
{
    const unsigned char *start = cursor->at;
    bool whole;
    if (!TakeNumber(cursor, &whole))
        return NULL;
    char *token = CopyBytes((const char *)start, (size_t)(cursor->at - start));
    if (!token)
        return NULL;
    Com_Json *value = whole ? WholeNumber(token) : NULL;
    if (!value) {
        /* a fraction, an exponent or a whole number too large for 64 bits */
        const double number = strtod(token, NULL);
        value = isfinite(number) ? Com_JsonFloat(number) : NULL;
    }
    free(token);
    return value;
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

/* An explicit stack, so a hostile file cannot exhaust the call stack. */
typedef struct {
    Cursor cursor;
    Com_Json *root;
    Frame *stack; /* the open containers */
    size_t depth, capacity;
} Parser;

/* A value that holds no other. */
static Com_Json *ReadScalar(Cursor *cursor)
{
    if (*cursor->at == '"') {
        char *bytes;
        size_t size;
        return ReadString(cursor, &bytes, &size) ? TakeString(bytes, size) : NULL;
    }
    if (*cursor->at == '-' || IsDigit(cursor))
        return ReadNumber(cursor);
    if (Literal(cursor, "true"))
        return Com_JsonBool(true);
    if (Literal(cursor, "false"))
        return Com_JsonBool(false);
    return Literal(cursor, "null") ? Com_JsonNull() : NULL;
}

/* Puts a container on the stack and reads the key of its first member. */
static bool OpenContainer(Parser *parser, Com_Json *container)
{
    if (parser->depth == parser->capacity) {
        const size_t grown = parser->capacity ? parser->capacity * 2 : 16;
        Frame *bigger = realloc(parser->stack, grown * sizeof *bigger);
        if (!bigger)
            return false;
        parser->stack = bigger;
        parser->capacity = grown;
    }
    Frame *top = &parser->stack[parser->depth++];
    *top = (Frame){container, NULL, 0};
    return !Com_JsonIsObject(container) || ReadKey(&parser->cursor, top);
}

/* Reads one value and puts it where it belongs. *opened tells of a container that still waits for its first item. */
static bool ReadValue(Parser *parser, bool *opened)
{
    Cursor *cursor = &parser->cursor;
    *opened = false;
    SkipSpace(cursor);
    if (cursor->at >= cursor->end)
        return false;
    const bool object = *cursor->at == '{', container = object || *cursor->at == '[';
    Com_Json *value;
    if (container) {
        if (parser->depth == COM_JSON_MAX_DEPTH)
            return false;
        ++cursor->at;
        value = object ? Com_JsonObject() : Com_JsonArray();
    } else {
        value = ReadScalar(cursor);
    }
    if (!value || !Attach(&parser->root, parser->depth ? &parser->stack[parser->depth - 1] : NULL, value))
        return false;
    if (!container)
        return true;
    SkipSpace(cursor);
    if (Take(cursor, object ? '}' : ']'))
        return true; /* an empty container is finished at once */
    *opened = true;
    return OpenContainer(parser, value);
}

/* After a value: steps to the next member or item, or past the end of the open containers. *more tells of a value that
 * follows. */
static bool EndValue(Parser *parser, bool *more)
{
    *more = false;
    while (parser->depth) {
        Frame *top = &parser->stack[parser->depth - 1];
        const bool object = top->container->type == COM_JSON_OBJECT;
        SkipSpace(&parser->cursor);
        if (Take(&parser->cursor, ',')) {
            *more = true;
            return !object || ReadKey(&parser->cursor, top);
        }
        if (!Take(&parser->cursor, object ? '}' : ']'))
            return false;
        --parser->depth;
    }
    return true;
}

/* Nesting past COM_JSON_MAX_DEPTH is refused, which keeps every parsed tree within what the writer and the copy
 * accept. */
Com_Json *Com_JsonParse(const char *text, size_t length)
{
    if (!text)
        return NULL;
    Parser parser = {.cursor = {(const unsigned char *)text, (const unsigned char *)text + length}};
    if (length >= 3 && !memcmp(text, "\xEF\xBB\xBF", 3))
        parser.cursor.at += 3;
    bool ok = true, more = true;
    while (ok && more) {
        bool opened;
        ok = ReadValue(&parser, &opened);
        if (ok && !opened)
            ok = EndValue(&parser, &more);
    }
    SkipSpace(&parser.cursor);
    ok = ok && parser.cursor.at == parser.cursor.end;
    for (size_t i = 0; i < parser.depth; ++i)
        free(parser.stack[i].key);
    free(parser.stack);
    if (ok)
        return parser.root;
    Com_JsonFree(parser.root);
    return NULL;
}

/* ---- the writer ---- */
static void PutExponent(Buffer *buffer, int exponent)
{
    char text[16]; /* "e", a sign and up to 10 digits of an int */
    const char sign = exponent < 0 ? '-' : '+';
    const int magnitude = exponent < 0 ? -exponent : exponent;
    PutPrinted(buffer, text, snprintf(text, sizeof text, "e%c%02d", sign, magnitude));
}

enum { MOST_DIGITS = 24 };

/* The shortest digits that read back as the same positive double. Gives the place of the decimal point after them. */
static int ShortestDigits(double value, char digits[MOST_DIGITS], int *count)
{
    char scientific[40] = "";
    for (int precision = 0; precision <= 17; ++precision) {
        const int written = snprintf(scientific, sizeof scientific, "%.*e", precision, value);
        if (written > 0 && strtod(scientific, NULL) == value)
            break;
    }
    int k = 0;
    const char *c = scientific;
    for (; *c && *c != 'e' && k < MOST_DIGITS - 1; ++c)
        if (*c >= '0' && *c <= '9')
            digits[k++] = *c;
    while (*c && *c != 'e')
        ++c;
    const int exponent = *c ? (int)strtol(c + 1, NULL, 10) : 0;
    while (k > 1 && digits[k - 1] == '0')
        --k;
    *count = k;
    return exponent + 1;
}

static void PutZeros(Buffer *buffer, int count)
{
    for (int i = 0; i < count; ++i)
        PutChar(buffer, '0');
}

/* Writes k digits with the decimal point after n of them. */
static void PutDigits(Buffer *buffer, const char *digits, int k, int n)
{
    if (n > 15 || n <= -4) {
        PutChar(buffer, digits[0]);
        if (k > 1) {
            PutChar(buffer, '.');
            Put(buffer, digits + 1, (size_t)(k - 1));
        }
        PutExponent(buffer, n - 1);
    } else if (n <= 0) {
        PutText(buffer, "0.");
        PutZeros(buffer, -n);
        Put(buffer, digits, (size_t)k);
    } else if (k <= n) {
        Put(buffer, digits, (size_t)k);
        PutZeros(buffer, n - k);
        PutText(buffer, ".0");
    } else {
        Put(buffer, digits, (size_t)n);
        PutChar(buffer, '.');
        Put(buffer, digits + n, (size_t)(k - n));
    }
}

/* The shortest digits that read back as the same double, laid out as the settings files always had them: a whole value
 * keeps ".0", a decimal point is used from 1e-4 up to below 1e15, and an exponent has at least two digits. */
void Com_JsonFormatNumber(double value, char *out, size_t capacity)
{
    if (!out || !capacity)
        return;
    Buffer buffer = {0};
    const bool finite = isfinite(value);
    if (finite && signbit(value)) {
        PutChar(&buffer, '-');
        value = -value;
    }
    if (!finite) {
        PutText(&buffer, "null");
    } else if (value == 0) {
        PutText(&buffer, "0.0");
    } else {
        char digits[MOST_DIGITS] = {'0'};
        int count;
        const int point = ShortestDigits(value, digits, &count);
        PutDigits(&buffer, digits, count, point);
    }
    if (snprintf(out, capacity, "%s", buffer.failed || !buffer.data ? "null" : buffer.data) < 0)
        out[0] = '\0';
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
            PutPrinted(buffer, code, snprintf(code, sizeof code, "\\u%04x", c));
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

static bool PutValue(Buffer *buffer, const Com_Json *value, int indent, int level);

/* The key of a member and its colon. */
static bool PutKey(Buffer *buffer, const Member *member, int indent)
{
    if (!PutQuoted(buffer, member->key, member->length))
        return false;
    PutText(buffer, indent >= 0 ? ": " : ":");
    return true;
}

static bool PutContainer(Buffer *buffer, const Com_Json *value, int indent, int level)
{
    if (level >= COM_JSON_MAX_DEPTH)
        return false;
    const bool object = value->type == COM_JSON_OBJECT;
    const size_t count = Com_JsonSize(value);
    PutChar(buffer, object ? '{' : '[');
    for (size_t i = 0; i < count; ++i) {
        if (i)
            PutChar(buffer, ',');
        if (indent >= 0)
            PutIndent(buffer, indent, level + 1);
        if (object && !PutKey(buffer, &value->as.object.members[i], indent))
            return false;
        if (!PutValue(buffer, Com_JsonAt(value, i), indent, level + 1))
            return false;
    }
    if (count && indent >= 0)
        PutIndent(buffer, indent, level);
    PutChar(buffer, object ? '}' : ']');
    return true;
}

static bool PutValue(Buffer *buffer, const Com_Json *value, int indent, int level)
{
    char text[40];
    switch (Com_JsonType(value)) {
    case COM_JSON_NULL: PutText(buffer, "null"); return true;
    case COM_JSON_BOOL: PutText(buffer, value->as.boolean ? "true" : "false"); return true;
    case COM_JSON_INTEGER:
        PutPrinted(buffer, text, snprintf(text, sizeof text, "%lld", value->as.integer));
        return true;
    case COM_JSON_UNSIGNED:
        PutPrinted(buffer, text, snprintf(text, sizeof text, "%llu", value->as.whole));
        return true;
    case COM_JSON_FLOAT: Com_JsonFormatNumber(value->as.number, text, sizeof text); PutText(buffer, text); return true;
    case COM_JSON_STRING: return PutQuoted(buffer, value->as.string.bytes, value->as.string.length);
    case COM_JSON_ARRAY:
    case COM_JSON_OBJECT: return PutContainer(buffer, value, indent, level);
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
