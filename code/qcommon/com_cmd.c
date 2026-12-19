/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_public.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* Quirk, old N64 limit erased: the old parser held 16 arguments of 255 bytes and called a longer command invalid. Quirk,
 * authentic feel kept: a quoted empty string "" is still an argument, and a // comment runs to the end of the line.
 * One pass over the first command of text. With out and argv it writes the arguments, without them it only counts the
 * arguments and the bytes they need, so the caller allocates exactly once. Returns false for an unterminated quote. */
static bool scan(const char *text, char *out, char **argv, size_t *argc_out, size_t *bytes_out,
                 const char **remaining) {
    const char *p = text;
    bool valid = true;
    size_t argc = 0, bytes = 0;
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
        size_t start = bytes;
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
            if (out)
                out[bytes] = value;
            ++bytes;
        }
        if (quoted)
            valid = false;
        if (began) {
            if (out) {
                out[bytes] = '\0';
                argv[argc] = out + start;
            }
            ++bytes;
            ++argc;
        }
    }
    if (*p)
        ++p;
    *remaining = p;
    *argc_out = argc;
    *bytes_out = bytes;
    return valid;
}
bool Com_ParseCommand(const char *text, Com_Command *command, const char **remaining) {
    *command = (Com_Command){0};
    size_t argc, bytes;
    const char *end;
    bool valid = scan(text, NULL, NULL, &argc, &bytes, &end);
    *remaining = end;
    if (!valid)
        return false;
    if (!argc)
        return true;
    char **argv = malloc((argc + 1) * sizeof *argv);
    char *storage = malloc(bytes);
    if (!argv || !storage) {
        free(argv);
        free(storage);
        return false;
    }
    scan(text, storage, argv, &argc, &bytes, &end);
    argv[argc] = NULL;
    command->argc = argc;
    command->argv = argv;
    command->storage = storage;
    return true;
}
void Com_CommandRelease(Com_Command *command) {
    free(command->argv);
    free(command->storage);
    *command = (Com_Command){0};
}

static bool valid_name(const char *name) {
    if (!name || !*name)
        return false;
    for (const char *p = name; *p; ++p)
        if ((unsigned char)*p <= ' ' || *p == '"' || *p == ';' || *p == '\\' || *p == 0x7f)
            return false;
    return !(name[0] == '/' && name[1] == '/');
}
static char *duplicate(const char *text) {
    size_t size = strlen(text) + 1;
    char *copy = malloc(size);
    if (copy)
        memcpy(copy, text, size);
    return copy;
}
const Com_CommandEntry *Com_CommandFind(const Com_CommandBuffer *buffer, const char *name) {
    for (size_t i = 0; name && i < buffer->count; ++i)
        if (strcmp(buffer->entries[i].name, name) == 0)
            return &buffer->entries[i];
    return NULL;
}
const char *Com_CommandHelp(const Com_CommandBuffer *buffer, const char *name) {
    const Com_CommandEntry *entry = Com_CommandFind(buffer, name);
    return entry ? entry->help : NULL;
}
bool Com_CommandRegisterHelp(Com_CommandBuffer *buffer, const char *name, const char *help,
                             Com_CommandFn function, void *context) {
    if (!valid_name(name) || !function || Com_CommandFind(buffer, name))
        return false;
    if (buffer->count == buffer->capacity) {
        size_t capacity = buffer->capacity ? buffer->capacity * 2 : 16;
        if (capacity <= buffer->capacity || capacity > SIZE_MAX / sizeof *buffer->entries)
            return false;
        Com_CommandEntry *grown = realloc(buffer->entries, capacity * sizeof *grown);
        if (!grown)
            return false;
        buffer->entries = grown;
        buffer->capacity = capacity;
    }
    char *name_copy = duplicate(name), *help_copy = duplicate(help ? help : "");
    if (!name_copy || !help_copy) {
        free(name_copy);
        free(help_copy);
        return false;
    }
    buffer->entries[buffer->count++] =
        (Com_CommandEntry){.name = name_copy, .help = help_copy, .function = function, .context = context};
    return true;
}
bool Com_CommandRegister(Com_CommandBuffer *buffer, const char *name, Com_CommandFn function,
                         void *context) {
    return Com_CommandRegisterHelp(buffer, name, NULL, function, context);
}
bool Com_CommandUnregister(Com_CommandBuffer *buffer, const char *name) {
    const Com_CommandEntry *entry = Com_CommandFind(buffer, name);
    if (!entry)
        return false;
    size_t index = (size_t)(entry - buffer->entries);
    free(buffer->entries[index].name);
    free(buffer->entries[index].help);
    memmove(&buffer->entries[index], &buffer->entries[index + 1],
            (buffer->count - index - 1) * sizeof *buffer->entries);
    --buffer->count;
    return true;
}
size_t Com_CommandUnregisterContext(Com_CommandBuffer *buffer, const void *context) {
    size_t kept = 0, removed = 0;
    if (!context)
        return 0;
    for (size_t i = 0; i < buffer->count; ++i) {
        if (buffer->entries[i].context == context) {
            free(buffer->entries[i].name);
            free(buffer->entries[i].help);
            ++removed;
        } else {
            buffer->entries[kept++] = buffer->entries[i];
        }
    }
    buffer->count = kept;
    return removed;
}
void Com_CommandBufferFree(Com_CommandBuffer *buffer) {
    for (size_t i = 0; i < buffer->count; ++i) {
        free(buffer->entries[i].name);
        free(buffer->entries[i].help);
    }
    free(buffer->entries);
    free(buffer->text);
    *buffer = (Com_CommandBuffer){0};
}

static bool has_prefix(const char *name, const char *prefix) {
    return strncmp(name, prefix, strlen(prefix)) == 0;
}
size_t Com_CommandCompleteCount(const Com_CommandBuffer *buffer, const char *prefix) {
    size_t matches = 0;
    for (size_t i = 0; prefix && i < buffer->count; ++i)
        matches += has_prefix(buffer->entries[i].name, prefix);
    return matches;
}
/* The match of rank index in name order: the one with exactly index other matches before it. */
const Com_CommandEntry *Com_CommandCompleteAt(const Com_CommandBuffer *buffer, const char *prefix, size_t index) {
    for (size_t i = 0; prefix && i < buffer->count; ++i) {
        const char *name = buffer->entries[i].name;
        if (!has_prefix(name, prefix))
            continue;
        size_t before = 0;
        for (size_t j = 0; j < buffer->count; ++j) {
            const char *other = buffer->entries[j].name;
            if (j != i && has_prefix(other, prefix) && strcmp(other, name) < 0)
                ++before;
        }
        if (before == index)
            return &buffer->entries[i];
    }
    return NULL;
}
size_t Com_CommandComplete(const Com_CommandBuffer *buffer, const char *prefix, char *common, size_t capacity) {
    if (!prefix) {
        if (capacity)
            common[0] = '\0';
        return 0;
    }
    size_t matches = 0, shared = 0;
    const char *first = NULL;
    for (size_t i = 0; i < buffer->count; ++i) {
        const char *name = buffer->entries[i].name;
        if (!has_prefix(name, prefix))
            continue;
        if (!matches++) {
            first = name;
            shared = strlen(name);
            continue;
        }
        size_t n = 0;
        while (n < shared && name[n] == first[n])
            ++n;
        shared = n;
    }
    const char *source = matches ? first : prefix;
    size_t length = matches ? shared : strlen(prefix);
    if (capacity) {
        if (length >= capacity)
            length = capacity - 1;
        memcpy(common, source, length);
        common[length] = '\0';
    }
    return matches;
}

/* Room for `extra` more bytes and the NUL. Grows by doubling; false, with the queue untouched, on overflow or no memory. */
static bool queue_reserve(Com_CommandBuffer *buffer, size_t extra) {
    if (extra > SIZE_MAX - buffer->length - 1)
        return false;
    size_t needed = buffer->length + extra + 1;
    if (needed <= buffer->text_capacity)
        return true;
    size_t capacity = buffer->text_capacity ? buffer->text_capacity : 256;
    while (capacity < needed) {
        if (capacity > SIZE_MAX / 2) {
            capacity = needed;
            break;
        }
        capacity *= 2;
    }
    char *grown = realloc(buffer->text, capacity);
    if (!grown)
        return false;
    buffer->text = grown;
    buffer->text_capacity = capacity;
    return true;
}
void Com_CommandClear(Com_CommandBuffer *buffer) {
    buffer->length = 0;
    if (buffer->text)
        buffer->text[0] = '\0';
}
bool Com_CommandAppend(Com_CommandBuffer *buffer, const char *text) {
    if (!text)
        return false;
    size_t size = strlen(text);
    if (size > SIZE_MAX - 1 || !queue_reserve(buffer, size + 1))
        return false;
    memcpy(buffer->text + buffer->length, text, size);
    buffer->length += size;
    buffer->text[buffer->length++] = '\n';
    buffer->text[buffer->length] = '\0';
    return true;
}
bool Com_CommandPrepend(Com_CommandBuffer *buffer, const char *text) {
    if (!text)
        return false;
    size_t size = strlen(text);
    if (size > SIZE_MAX - 1 || !queue_reserve(buffer, size + 1))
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
        if (valid && command.argc) {
            const Com_CommandEntry *entry = Com_CommandFind(buffer, command.argv[0]);
            if (entry) {
                /* The handler may register or remove commands, so it runs from a copy of the entry. */
                Com_CommandFn function = entry->function;
                void *context = entry->context;
                function(context, &command);
            } else if (buffer->unknown) {
                buffer->unknown(buffer->unknown_context, &command);
            }
        }
        Com_CommandRelease(&command);
    }
    return executed;
}
