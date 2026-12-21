/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_public.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool valid_name(const char *name) {
    if (!name || !*name || strlen(name) >= COM_NAME)
        return false;
    /* Names are written as unquoted command tokens; values have their own escaping. */
    if (name[0] == '/' && name[1] == '/')
        return false;
    for (const unsigned char *p = (const unsigned char *)name; *p; ++p)
        if (*p <= 32 || *p == 127 || *p == ';' || *p == '\"' || *p == '\\')
            return false;
    return true;
}
static bool valid_value(const char *value) {
    return value && strlen(value) < COM_VALUE;
}
/* The value the archive keeps for a variable, or NULL when it is not archived this run. */
static const char *archived_value(const Com_Cvar *var) {
    if (var->override == 2)
        return NULL;
    return var->override == 1 && !strcmp(var->value, var->applied) ? var->kept : var->value;
}
const Com_Cvar *Com_CvarFind(const Com_Cvars *vars, const char *name) {
    if (!name)
        return NULL;
    for (size_t i = 0; i < vars->count; ++i)
        if (strcmp(vars->entries[i].name, name) == 0)
            return &vars->entries[i];
    return NULL;
}
Com_Cvar *Com_CvarRegister(Com_Cvars *vars, const char *name, const char *value, unsigned flags) {
    if (!valid_name(name) || !valid_value(value))
        return NULL;
    for (size_t i = 0; i < vars->count; ++i)
        if (strcmp(vars->entries[i].name, name) == 0)
            return &vars->entries[i];
    if (vars->count == COM_CVARS)
        return NULL;
    Com_Cvar *var = &vars->entries[vars->count++];
    *var = (Com_Cvar){.flags = flags};
    memcpy(var->name, name, strlen(name) + 1);
    memcpy(var->value, value, strlen(value) + 1);
    memcpy(var->initial, value, strlen(value) + 1);
    return var;
}
bool Com_CvarReset(Com_Cvars *vars, const char *name) {
    const Com_Cvar *var = Com_CvarFind(vars, name);
    char initial[COM_VALUE];
    if (!var)
        return false;
    memcpy(initial, var->initial, sizeof initial);
    return Com_CvarSet(vars, name, initial);
}
bool Com_CvarSet(Com_Cvars *vars, const char *name, const char *value) {
    if (!valid_name(name) || !valid_value(value))
        return false;
    for (size_t i = 0; i < vars->count; ++i) {
        Com_Cvar *var = &vars->entries[i];
        if (name && strcmp(var->name, name) == 0) {
            if (var->flags & COM_CVAR_READONLY)
                return false;
            if (var->validate && !var->validate(var->validation_context, value))
                return false;
            memcpy(var->value, value, strlen(value) + 1);
            return true;
        }
    }
    return false;
}
const char *Com_CvarArchivedValue(const Com_Cvars *vars, const char *name) {
    const Com_Cvar *var = Com_CvarFind(vars, name);
    return var ? archived_value(var) : NULL;
}
bool Com_CvarRestore(Com_Cvars *vars, const char *name, const char *value, const char *archived) {
    if (!valid_name(name) || !valid_value(value) || (archived && !valid_value(archived)))
        return false;
    Com_Cvar *var = (Com_Cvar *)Com_CvarFind(vars, name);
    if (!var || (var->flags & COM_CVAR_READONLY) ||
        (var->validate && !var->validate(var->validation_context, value)))
        return false;
    memcpy(var->value, value, strlen(value) + 1);
    if (!archived) {
        var->override = 2;
    } else if (strcmp(archived, value)) {
        var->override = 1;
        memcpy(var->kept, archived, strlen(archived) + 1);
        memcpy(var->applied, value, strlen(value) + 1);
    } else {
        var->override = 0;
    }
    return true;
}
bool Com_CvarSetArchived(Com_Cvars *vars, const char *name, const char *value) {
    return Com_CvarRestore(vars, name, value, value);
}
bool Com_CvarSetValidator(Com_Cvars *vars, const char *name, Com_CvarValidateFn validate,
                          void *context) {
    if (!valid_name(name) || !validate)
        return false;
    for (size_t i = 0; i < vars->count; ++i) {
        Com_Cvar *var = &vars->entries[i];
        if (!strcmp(var->name, name)) {
            if (var->validate || !validate(context, var->value))
                return false;
            var->validate = validate;
            var->validation_context = context;
            return true;
        }
    }
    return false;
}
float Com_CvarNumber(const Com_Cvars *vars, const char *name) {
    const Com_Cvar *var = Com_CvarFind(vars, name);
    if (!var)
        return 0.0f;
    char *end = NULL;
    float number = strtof(var->value, &end);
    return end != var->value && *end == '\0' && isfinite(number) ? number : 0.0f;
}
size_t Com_CvarWriteArchive(const Com_Cvars *vars, char *out, size_t capacity) {
    if (!out || !capacity)
        return 0;
    size_t used = 0;
    out[0] = '\0';
    for (size_t i = 0; i < vars->count; ++i) {
        const Com_Cvar *var = &vars->entries[i];
        if (!(var->flags & COM_CVAR_ARCHIVE))
            continue;
        /* A command line override is for this run only: write what the variable held before it. */
        const char *shown = archived_value(var);
        if (!shown)
            continue;
        char escaped[COM_VALUE * 2];
        size_t length = 0;
        for (const char *p = shown; *p; ++p) {
            if (*p == '"' || *p == '\\')
                escaped[length++] = '\\';
            escaped[length++] = *p;
        }
        escaped[length] = '\0';
        int n = snprintf(out + used, capacity - used, "seta %s \"%s\"\n", var->name, escaped);
        if (n < 0 || (size_t)n >= capacity - used) {
            out[0] = '\0';
            return 0;
        }
        used += (size_t)n;
    }
    return used;
}
