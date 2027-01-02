/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The letters of a player name while it is typed. See name_edit.h.
 */
#include "ui/name_edit.h"

#include <string.h>

/** The letters of a name. */
typedef struct NameLetters {
    uint32_t letter[COM_PAKNAME_LETTERS];
    int count;
} NameLetters;

/**
 * Reads the letters of a name.
 * @param text The name in UTF-8.
 * @return Them, no more than a new name may have.
 */
static NameLetters letters_read(const char *text)
{
    NameLetters name = {0};
    const size_t size = strlen(text);
    for (size_t at = 0; at < size && name.count <= NAME_EDIT_LAST;)
        name.letter[name.count++] = motech_utf8_next(text, size, &at);
    return name;
}

/**
 * Writes the letters of a name back.
 * @param out Receives the name.
 * @param name Them, each one of a pak name.
 */
static void letters_write(char out[COM_PAKNAME_TEXT], const NameLetters *name)
{
    size_t length = 0;
    memset(out, 0, COM_PAKNAME_TEXT);
    for (int i = 0; i < name->count; ++i)
        length += Com_Utf8Put(name->letter[i], out + length);
}

int NameEdit_Begin(char name[COM_PAKNAME_TEXT], const char *from)
{
    const NameLetters letters = letters_read(from);
    letters_write(name, &letters);
    return letters.count < NAME_EDIT_LAST ? letters.count : NAME_EDIT_LAST;
}

uint32_t NameEdit_Letter(const char name[COM_PAKNAME_TEXT], int cursor)
{
    const NameLetters letters = letters_read(name);
    return cursor >= 0 && cursor < letters.count ? letters.letter[cursor] : 0;
}

void NameEdit_Turn(char name[COM_PAKNAME_TEXT], int cursor, int delta, Com_FontHas has, const void *font)
{
    NameLetters letters = letters_read(name);
    if (cursor < letters.count)
        letters.letter[cursor] = Com_PakNameStep(letters.letter[cursor], delta, has, font);
    else
        letters.letter[letters.count++] = 'A';
    letters_write(name, &letters);
}

void NameEdit_Walk(const char name[COM_PAKNAME_TEXT], int *cursor, int delta)
{
    const int count = letters_read(name).count;
    const int last = count < NAME_EDIT_LAST ? count : NAME_EDIT_LAST;
    if (delta < 0 && *cursor > 0)
        --*cursor;
    else if (delta > 0 && *cursor < last)
        ++*cursor;
}

void NameEdit_Move(char name[COM_PAKNAME_TEXT], int *cursor, int delta)
{
    if (delta < 0 && *cursor > 0)
        --*cursor;
    else if (delta > 0 && *cursor < NAME_EDIT_LAST)
        ++*cursor;
    NameLetters letters = letters_read(name);
    while (letters.count <= *cursor)
        letters.letter[letters.count++] = 'A';
    letters_write(name, &letters);
}

void NameEdit_Type(char name[COM_PAKNAME_TEXT], int *cursor, uint32_t letter)
{
    NameLetters letters = letters_read(name);
    letters.letter[*cursor] = letter;
    if (letters.count <= *cursor)
        letters.count = *cursor + 1;
    letters_write(name, &letters);
    if (*cursor < NAME_EDIT_LAST)
        ++*cursor;
}

void NameEdit_Erase(char name[COM_PAKNAME_TEXT], int *cursor)
{
    NameLetters letters = letters_read(name);
    if (*cursor >= letters.count && *cursor > 0)
        --*cursor;
    letters.count = *cursor;
    letters_write(name, &letters);
}

size_t NameEdit_Trim(char name[COM_PAKNAME_TEXT])
{
    size_t length = strlen(name);
    while (length > 0 && name[length - 1] == ' ')
        name[--length] = '\0';
    return length;
}
