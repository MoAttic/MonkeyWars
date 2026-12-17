/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_public.h"
#include <ctype.h>
#include <string.h>

bool Com_ParseCommand(const char *text, Com_Command *command, const char **remaining) {
    *command = (Com_Command){0};
    const char *p = text;
    bool valid = true;
    while (*p && *p != '\n' && *p != ';') {
        if (isspace((unsigned char)*p)) {
            ++p;
            continue;
        }
        if (p[0] == '/' && p[1] == '/') {
            while (*p && *p != '\n')
                ++p;
            break;
        }
        bool quoted = false, began = false;
        size_t length = 0;
        while (*p) {
            if (!quoted && (isspace((unsigned char)*p) || *p == ';'))
                break;
            began = true;
            if (*p == '"') {
                quoted = !quoted;
                ++p;
                continue;
            }
            char value = *p++;
            if (value == '\\' && (*p == '"' || *p == '\\'))
                value = *p++;
            if (command->argc < COM_COMMAND_ARGS && length + 1 < COM_COMMAND_TEXT)
                command->argv[command->argc][length++] = value;
            else
                valid = false;
        }
        if (quoted)
            valid = false;
        if (began) {
            if (command->argc < COM_COMMAND_ARGS)
                ++command->argc;
            else
                valid = false;
        }
    }
    if (*p)
        ++p;
    *remaining = p;
    return valid;
}
bool Com_CommandRegister(Com_CommandBuffer *buffer, const char *name, Com_CommandFn function,
                         void *context) {
    if (!name || !*name || strlen(name) >= COM_NAME || !function || buffer->count == COM_COMMANDS)
        return false;
    for (size_t i = 0; i < buffer->count; ++i)
        if (strcmp(buffer->entries[i].name, name) == 0)
            return false;
    Com_CommandEntry *entry = &buffer->entries[buffer->count++];
    memcpy(entry->name, name, strlen(name) + 1);
    entry->function = function;
    entry->context = context;
    return true;
}
bool Com_CommandAppend(Com_CommandBuffer *buffer, const char *text) {
    size_t size = strlen(text);
    if (size + 1 >= sizeof(buffer->text) - buffer->length)
        return false;
    memcpy(buffer->text + buffer->length, text, size);
    buffer->length += size;
    buffer->text[buffer->length++] = '\n';
    buffer->text[buffer->length] = '\0';
    return true;
}
bool Com_CommandPrepend(Com_CommandBuffer *buffer, const char *text) {
    if (!text || buffer->length >= sizeof buffer->text)
        return false;
    size_t size = strlen(text);
    if (size >= sizeof buffer->text - buffer->length - 1)
        return false;
    memmove(buffer->text + size + 1, buffer->text, buffer->length + 1);
    memcpy(buffer->text, text, size);
    buffer->text[size] = '\n';
    buffer->length += size + 1;
    return true;
}
size_t Com_CommandExecute(Com_CommandBuffer *buffer, size_t budget) {
    size_t executed = 0;
    while (buffer->length && executed < budget) {
        Com_Command command;
        const char *remaining;
        bool valid = Com_ParseCommand(buffer->text, &command, &remaining);
        size_t consumed = (size_t)(remaining - buffer->text);
        memmove(buffer->text, remaining, buffer->length - consumed + 1);
        buffer->length -= consumed;
        ++executed;
        if (!valid || !command.argc)
            continue;
        for (size_t i = 0; i < buffer->count; ++i) {
            if (strcmp(command.argv[0], buffer->entries[i].name) == 0) {
                buffer->entries[i].function(buffer->entries[i].context, &command);
                break;
            }
        }
    }
    return executed;
}
