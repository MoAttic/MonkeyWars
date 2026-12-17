/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native files (settings.json, mod.json and the model metadata): a small JSON value with its own strict reader and
 * its own writer, and the atomic save of a document through the writer thread. An object keeps its members sorted by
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
    NATIVE_JSON_SCHEMA_VERSION = 1,
    /* settings.json is at schema 2 (controls store) and still reads schema 1, which loading migrates. */
    NATIVE_JSON_SETTINGS_SCHEMA_VERSION = 2,
    NATIVE_JSON_MAX_DOCUMENT_BYTES = 1024 * 1024
};

typedef enum {
    NATIVE_JSON_NULL,
    NATIVE_JSON_BOOL,
    NATIVE_JSON_INTEGER,  /* a whole number that fits a long long */
    NATIVE_JSON_UNSIGNED, /* a whole number above the long long range that fits an unsigned long long */
    NATIVE_JSON_FLOAT,
    NATIVE_JSON_STRING,
    NATIVE_JSON_ARRAY,
    NATIVE_JSON_OBJECT
} NativeJsonType;
typedef struct NativeJson NativeJson;

/* New values, NULL when memory is gone. Strings are copied and may hold NUL bytes (the N form). */
NativeJson *NativeJson_Null(void);
NativeJson *NativeJson_Bool(bool value);
NativeJson *NativeJson_Integer(long long value);
NativeJson *NativeJson_Float(double value);
NativeJson *NativeJson_String(const char *text);
NativeJson *NativeJson_StringN(const char *text, size_t length);
NativeJson *NativeJson_Array(void);
NativeJson *NativeJson_Object(void);
NativeJson *NativeJson_Copy(const NativeJson *value);
void NativeJson_Free(NativeJson *value);

/* A NULL value reads as JSON null, so a missing member and a null member read the same. */
NativeJsonType NativeJson_Type(const NativeJson *value);
bool NativeJson_IsNull(const NativeJson *value);
bool NativeJson_IsBool(const NativeJson *value);
bool NativeJson_IsInteger(const NativeJson *value); /* INTEGER or UNSIGNED */
bool NativeJson_IsNumber(const NativeJson *value);  /* INTEGER, UNSIGNED or FLOAT */
bool NativeJson_IsString(const NativeJson *value);
bool NativeJson_IsArray(const NativeJson *value);
bool NativeJson_IsObject(const NativeJson *value);
bool NativeJson_GetBool(const NativeJson *value);
/* A number as a long long (an UNSIGNED value wraps, a FLOAT value truncates). 0 for any other value. */
long long NativeJson_GetInteger(const NativeJson *value);
double NativeJson_GetNumber(const NativeJson *value);
/* The string bytes, always NUL terminated after length. NULL for any other value. */
const char *NativeJson_GetString(const NativeJson *value, size_t *length);

/* Members of an object or items of an array, in order. 0 for any other value. */
size_t NativeJson_Size(const NativeJson *value);
const char *NativeJson_KeyAt(const NativeJson *object, size_t index, size_t *length);
NativeJson *NativeJson_At(const NativeJson *container, size_t index);
/* The member of an object, or NULL when the value is not an object or has no such member. */
NativeJson *NativeJson_Member(const NativeJson *object, const char *key);
NativeJson *NativeJson_MemberN(const NativeJson *object, const char *key, size_t length);
bool NativeJson_Contains(const NativeJson *object, const char *key);
/* The object member key, made an empty object when it is missing or not an object. NULL when document is not an
 * object or memory is gone. */
NativeJson *NativeJson_Section(NativeJson *document, const char *key);
/* Sets the member and takes value (it is freed on failure). False when object is not an object or memory is gone. */
bool NativeJson_Set(NativeJson *object, const char *key, NativeJson *value);
bool NativeJson_SetN(NativeJson *object, const char *key, size_t length, NativeJson *value);
/* Removes a member, at index for the At form. */
void NativeJson_Erase(NativeJson *object, const char *key);
void NativeJson_EraseAt(NativeJson *object, size_t index);
bool NativeJson_Append(NativeJson *array, NativeJson *value);
/* Deep equality. Numbers compare by value across INTEGER, UNSIGNED and FLOAT. */
bool NativeJson_Equal(const NativeJson *a, const NativeJson *b);

/* Strict RFC 8259 text with an optional UTF-8 byte order mark: NULL when it is not one whole JSON value. */
NativeJson *NativeJson_Parse(const char *text, size_t length);
/* The text of a value (malloc'd, NUL terminated). indent below 0 is the compact form, else members go one to a line
 * with indent spaces a level. NULL when a string is not valid UTF-8 or memory is gone. */
char *NativeJson_Dump(const NativeJson *value, int indent, size_t *length);
/* A number as the writer prints it, into out (at least 32 bytes). */
void NativeJson_FormatNumber(double value, char *out, size_t capacity);

/* ---- the files ---- */
typedef enum { NATIVE_JSON_MISSING, NATIVE_JSON_READY, NATIVE_JSON_INVALID, NATIVE_JSON_UNSUPPORTED } NativeJsonRead;
/* The bytes a file held when it was read (the base of a later save). present false is "the file did not exist". */
typedef struct {
    char *bytes;
    size_t length;
    bool present;
} NativeJsonText;
void NativeJson_TextFree(NativeJsonText *text);

/* directory and leaf joined by the platform separator (malloc'd), NULL when memory is gone. */
char *NativeJson_Join(const char *directory, const char *leaf);
/* The file as the game last saved it: a save the writer thread has not finished is read from the writer. Fills text on
 * READY. */
NativeJsonRead NativeJson_ReadText(const char *path, NativeJsonText *text);
/* Reads a document whose schema_version is 1 up to newest. A newer version is UNSUPPORTED. *document is always a new
 * value (an empty object unless READY) the caller frees. previous, when not NULL, gets the bytes read on READY. */
NativeJsonRead NativeJson_Read(const char *path, NativeJson **document, NativeJsonText *previous, int newest);
/* Saves the document and waits until the file is replaced (true) or the replace failed (false). previous NULL or not
 * present means the file must not exist yet. */
bool NativeJson_Write(const char *path, const NativeJson *document, const NativeJsonText *previous);
/* Hands the document to the writer thread and returns at once: true when it is queued. A later save of the same file
 * that has not started yet replaces this one, so a burst of saves is one write. A failed replace is reported on stderr
 * and by Flush. ReadText and Read see the queued bytes. */
bool NativeJson_WriteAsync(const char *path, const NativeJson *document, const NativeJsonText *previous);
/* Waits until every queued save is on the disk. False when one failed since the last Flush. */
bool NativeJson_Flush(void);
/* Flushes and stops the writer thread. It also runs at exit. */
void NativeJson_Shutdown(void);

#ifdef __cplusplus
}
#endif
#endif
