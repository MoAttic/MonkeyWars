/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native JSON documents (mod.json and the settings file): a small JSON value with its own strict reader and
 * its own writer, with no file access. An object keeps its members sorted by
 * key, byte by byte, so a file is written in one order whatever order it was read or built in. A key read twice keeps
 * its last value. */
#ifndef RAGE_NATIVE_JSON_H
#define RAGE_NATIVE_JSON_H
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    COM_JSON_MAX_DOCUMENT_BYTES = 1024 * 1024,
    COM_JSON_MAX_DEPTH = 512, /* containers inside one another: the reader, the writer and the copy refuse more */
    COM_JSON_MAX_INDENT = 16  /* spaces a level the writer accepts */
};

typedef enum {
    COM_JSON_NULL,
    COM_JSON_BOOL,
    COM_JSON_INTEGER,  /* a whole number that fits a long long */
    COM_JSON_UNSIGNED, /* a whole number above the long long range that fits an unsigned long long */
    COM_JSON_FLOAT,
    COM_JSON_STRING,
    COM_JSON_ARRAY,
    COM_JSON_OBJECT
} Com_JsonKind;
typedef struct Com_Json Com_Json;

/* New values, NULL when memory is gone. Strings are copied and may hold NUL bytes (the N form). */
Com_Json *Com_JsonNull(void);
Com_Json *Com_JsonBool(bool value);
Com_Json *Com_JsonInteger(long long value);
Com_Json *Com_JsonFloat(double value);
Com_Json *Com_JsonString(const char *text);
Com_Json *Com_JsonStringN(const char *text, size_t length);
Com_Json *Com_JsonArray(void);
Com_Json *Com_JsonObject(void);
Com_Json *Com_JsonCopy(const Com_Json *value);
void Com_JsonFree(Com_Json *value);

/* A NULL value reads as JSON null, so a missing member and a null member read the same. */
Com_JsonKind Com_JsonType(const Com_Json *value);
bool Com_JsonIsNull(const Com_Json *value);
bool Com_JsonIsBool(const Com_Json *value);
bool Com_JsonIsInteger(const Com_Json *value); /* INTEGER or UNSIGNED */
bool Com_JsonIsNumber(const Com_Json *value);  /* INTEGER, UNSIGNED or FLOAT */
bool Com_JsonIsString(const Com_Json *value);
bool Com_JsonIsArray(const Com_Json *value);
bool Com_JsonIsObject(const Com_Json *value);
bool Com_JsonGetBool(const Com_Json *value);
/* A number as a long long (an UNSIGNED value wraps, a FLOAT value truncates and stops at the ends of the range, NaN
 * is 0). 0 for any other value. */
long long Com_JsonGetInteger(const Com_Json *value);
double Com_JsonGetNumber(const Com_Json *value);
/* The string bytes, always NUL terminated after length. NULL for any other value. */
const char *Com_JsonGetString(const Com_Json *value, size_t *length);

/* Members of an object or items of an array, in order. 0 for any other value. */
size_t Com_JsonSize(const Com_Json *value);
const char *Com_JsonKeyAt(const Com_Json *object, size_t index, size_t *length);
Com_Json *Com_JsonAt(const Com_Json *container, size_t index);
/* The member of an object, or NULL when the value is not an object or has no such member. */
Com_Json *Com_JsonMember(const Com_Json *object, const char *key);
Com_Json *Com_JsonMemberN(const Com_Json *object, const char *key, size_t length);
bool Com_JsonContains(const Com_Json *object, const char *key);
/* The object member key, made an empty object when it is missing or not an object. NULL when document is not an
 * object or memory is gone. */
Com_Json *Com_JsonSection(Com_Json *document, const char *key);
/* Sets the member and takes value (it is freed on failure). False when object is not an object or memory is gone. */
bool Com_JsonSet(Com_Json *object, const char *key, Com_Json *value);
bool Com_JsonSetN(Com_Json *object, const char *key, size_t length, Com_Json *value);
/* Removes a member, at index for the At form. */
void Com_JsonErase(Com_Json *object, const char *key);
void Com_JsonEraseAt(Com_Json *object, size_t index);
bool Com_JsonAppend(Com_Json *array, Com_Json *value);

/* Strict RFC 8259 text with an optional UTF-8 byte order mark: NULL when it is not one whole JSON value or nests past
 * COM_JSON_MAX_DEPTH. */
Com_Json *Com_JsonParse(const char *text, size_t length);
/* The text of a value (malloc'd, NUL terminated). indent below 0 is the compact form, else members go one to a line
 * with indent spaces a level. NULL when a string is not valid UTF-8, indent is above COM_JSON_MAX_INDENT, the value
 * nests past COM_JSON_MAX_DEPTH or memory is gone. */
char *Com_JsonDump(const Com_Json *value, int indent, size_t *length);
/* A number as the writer prints it, into out (at least 32 bytes). */
void Com_JsonFormatNumber(double value, char *out, size_t capacity);

/* ---- the path join ---- */
/* directory and leaf joined by the platform separator (malloc'd), NULL when memory is gone. */
char *Com_JsonJoin(const char *directory, const char *leaf);
#ifdef __cplusplus
}
#endif
#endif
