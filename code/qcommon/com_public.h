/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COM_PUBLIC_H
#define COM_PUBLIC_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "com_fs.h"

#define COM_CONFIG "monkeywars.cfg" /* the archived config Com_WriteConfig writes (ioq3 q3config.cfg) */

/* The Controller Pak card file or off, set with seta in monkeywars.cfg; --cpak on the command line wins. */
#define COM_CONTROLLER_PAK "com_controllerPak"

/* Quake 3 style output cvars of the native build. r_renderer: auto, opengl, vulkan or software. r_adapter: auto or the
 * adapter's name. r_display: the monitor index Fullscreen and Borderless Window cover, 0 is the primary. */
#define COM_CVAR_RENDERER "r_renderer"
#define COM_CVAR_ADAPTER "r_adapter"
#define COM_CVAR_DISPLAY "r_display"

/* Quake 3 style audio output cvars of the native build. s_device: auto (system default) or a playback device name.
 * s_channels: auto, mono, stereo, 5.1 or 7.1. s_spatial: off, hrtf or surround. */
#define COM_CVAR_AUDIO_DEVICE "s_device"
#define COM_CVAR_AUDIO_CHANNELS "s_channels"
#define COM_CVAR_AUDIO_SPATIAL "s_spatial"

enum {
    COM_CVARS = 128,
    COM_NAME = 64,
    COM_VALUE = 128,
    COM_COMMAND_TEXT = 256, /* one console message line or error buffer; a command and its arguments have no limit */
    COM_COMMAND_QUEUE = 8192, /* the size of an archive or config scratch buffer; the command queue itself is unbounded */
    COM_CONSOLE_LINES = 32
};
typedef struct {
    unsigned char *base;
    size_t capacity, used;
} Com_Arena;
void Com_ArenaInit(Com_Arena *arena, void *storage, size_t capacity);
void *Com_ArenaAlloc(Com_Arena *arena, size_t size, size_t alignment);
void Com_ArenaReset(Com_Arena *arena);
struct Com_ZoneBlock;
typedef struct {
    struct Com_ZoneBlock *head;
} Com_Zone;
bool Com_ZoneInit(Com_Zone *zone, void *storage, size_t size);
void *Com_ZoneAlloc(Com_Zone *zone, size_t size);
bool Com_ZoneFree(Com_Zone *zone, void *memory);

typedef enum { COM_CVAR_NONE = 0, COM_CVAR_ARCHIVE = 1, COM_CVAR_READONLY = 2 } Com_CvarFlags;
typedef bool (*Com_CvarValidateFn)(void *context, const char *value);
typedef struct {
    char name[COM_NAME], value[COM_VALUE];
    unsigned flags;
    Com_CvarValidateFn validate;
    void *validation_context;
    /* Command line override for this run (see Com_RunLineApply). 1: the archive keeps `kept` while the value
     * still equals `applied`. 2: the variable exists only for this run and is never archived. */
    unsigned char override;
    char kept[COM_VALUE], applied[COM_VALUE];
    char initial[COM_VALUE]; /* the value it was registered with: what reset puts back */
} Com_Cvar;
typedef struct {
    Com_Cvar entries[COM_CVARS];
    size_t count;
} Com_Cvars;
Com_Cvar *Com_CvarRegister(Com_Cvars *vars, const char *name, const char *value, unsigned flags);
const Com_Cvar *Com_CvarFind(const Com_Cvars *vars, const char *name);
bool Com_CvarSet(Com_Cvars *vars, const char *name, const char *value);
/* Quake III's reset: puts the variable back to the value it was registered with, through its own check. False for an
 * unknown or read only variable or a value its check now refuses. */
bool Com_CvarReset(Com_Cvars *vars, const char *name);
/* The player's choice: sets the value and what the archive keeps, and ends any command line override. */
bool Com_CvarSetArchived(Com_Cvars *vars, const char *name, const char *value);
/* What the archive keeps for the variable: the value before a command line override, else the value.
 * NULL when the variable is unknown or exists only for this run. */
const char *Com_CvarArchivedValue(const Com_Cvars *vars, const char *name);
/* Puts back a value and archived value read earlier (archived NULL: the variable is for this run only).
 * False and no change when the variable refuses it. */
bool Com_CvarRestore(Com_Cvars *vars, const char *name, const char *value, const char *archived);
/* Validate the current value before installing a per-variable pre-set guard. */
bool Com_CvarSetValidator(Com_Cvars *vars, const char *name, Com_CvarValidateFn validate,
                          void *context);
float Com_CvarNumber(const Com_Cvars *vars, const char *name);
/* The archived config text (Quake III writeconfig): one `seta name "value"` line per COM_CVAR_ARCHIVE
 * variable, in registration order, NUL-terminated. Returns the length, or 0 when it does not fit. */
size_t Com_CvarWriteArchive(const Com_Cvars *vars, char *out, size_t capacity);

/* One parsed command. argv holds argc strings and a NULL after them, all in storage; Com_CommandRelease frees both.
 * A zeroed Com_Command is an empty one that Com_CommandRelease accepts. */
typedef struct {
    size_t argc;
    char **argv;
    char *storage;
} Com_Command;
typedef void (*Com_CommandFn)(void *context, const Com_Command *command);
/* A registered command. The name and help text are owned by the buffer. help is "" when none was given. */
typedef struct {
    char *name;
    char *help;
    Com_CommandFn function;
    void *context;
} Com_CommandEntry;
/* The pending command text and the registry. Both grow as needed and have no fixed limit: the text holds a NUL ended
 * run of newline ended commands, and the registry one entry per command. A zeroed buffer is empty and valid, and
 * Com_CommandBufferFree gives both back. `unknown`, when set, takes a command no entry names (Quake III's fall through
 * to the variables); with none, an unknown command is dropped as always. */
typedef struct {
    char *text;
    size_t length, text_capacity;
    Com_CommandEntry *entries;
    size_t count, capacity;
    Com_CommandFn unknown;
    void *unknown_context;
} Com_CommandBuffer;
/* Splits the first command of text (up to a newline or semicolon outside quotes) into command. False, with command
 * empty, for an unterminated quote or when memory runs out. Release a true result with Com_CommandRelease. */
bool Com_ParseCommand(const char *text, Com_Command *command, const char **remaining);
void Com_CommandRelease(Com_Command *command);
bool Com_CommandRegister(Com_CommandBuffer *buffer, const char *name, Com_CommandFn function,
                         void *context);
/* As Com_CommandRegister with a one line help text (NULL for none). False for a name that is empty, holds a space,
 * quote, semicolon or control character, is already registered, or when memory runs out. */
bool Com_CommandRegisterHelp(Com_CommandBuffer *buffer, const char *name, const char *help,
                             Com_CommandFn function, void *context);
/* Removes a command, keeping the order of the others. False when it is not registered. */
bool Com_CommandUnregister(Com_CommandBuffer *buffer, const char *name);
/* Removes every command registered with this context, keeping the order of the others, and answers how many went. This is
 * how a plugin unloads (Quake III's module shutdown): it registers its commands with its own state as the context. NULL
 * removes nothing. Safe from inside one of the removed commands. */
size_t Com_CommandUnregisterContext(Com_CommandBuffer *buffer, const void *context);
const Com_CommandEntry *Com_CommandFind(const Com_CommandBuffer *buffer, const char *name);
/* The help text of a command, "" when it has none, NULL when it is not registered. */
const char *Com_CommandHelp(const Com_CommandBuffer *buffer, const char *name);
/* Prefix completion, case sensitive. Matches come in name order. */
size_t Com_CommandCompleteCount(const Com_CommandBuffer *buffer, const char *prefix);
const Com_CommandEntry *Com_CommandCompleteAt(const Com_CommandBuffer *buffer, const char *prefix, size_t index);
/* Writes the longest text every match starts with (the prefix itself for no match, cut to capacity) and answers how
 * many commands match. */
size_t Com_CommandComplete(const Com_CommandBuffer *buffer, const char *prefix, char *common, size_t capacity);
/* Gives the registry and the queue back and empties the buffer. */
void Com_CommandBufferFree(Com_CommandBuffer *buffer);
/* Drops every pending command and keeps the registry. */
void Com_CommandClear(Com_CommandBuffer *buffer);
/* Queue text of any length. False only for NULL text or when memory runs out, and then the queue is unchanged. */
bool Com_CommandAppend(Com_CommandBuffer *buffer, const char *text);
/* Insert before pending commands; refusal leaves the queue byte-for-byte intact. */
bool Com_CommandPrepend(Com_CommandBuffer *buffer, const char *text);
/* Runs up to budget commands (SIZE_MAX for all pending) and answers how many it took. */
size_t Com_CommandExecute(Com_CommandBuffer *buffer, size_t budget);

typedef struct {
    uint32_t rate;
    uint32_t rate_num, rate_den;
    uint64_t accumulator, ticks;
} Com_TickClock;
typedef struct {
    uint32_t steps;
    double alpha;
    uint64_t dropped_ns;
} Com_TickResult;
bool Com_TickInit(Com_TickClock *clock, uint32_t rate);
bool Com_TickInitRational(Com_TickClock *clock, uint32_t num, uint32_t den);
void Com_TickReset(Com_TickClock *clock);
Com_TickResult Com_TickAdvance(Com_TickClock *clock, uint64_t elapsed_ns, uint32_t budget);

typedef struct {
    char root[4096]; /* the base directory: Com_FSPath names files under it */
    Com_FsSearch search;
} Com_Filesystem;
/* No mounts: every name resolves under data_directory (tests, tools). */
bool Com_FSInit(Com_Filesystem *filesystem, const char *data_directory);
/* The game's search path: <user>/base under <user>/mods/<fs_game> (fs_game may be empty: vanilla bytes). */
bool Com_FSStart(Com_Filesystem *filesystem, const char *user, const char *fs_game);
void Com_FSShutdown(Com_Filesystem *filesystem);
void *Com_FSLoad(const Com_Filesystem *filesystem, const char *relative, size_t maximum,
                 size_t *size);
bool Com_FSRead(const Com_Filesystem *filesystem, const char *relative, void *buffer,
                size_t capacity, size_t *size);
bool Com_FSPath(const Com_Filesystem *filesystem, const char *relative, char *path,
                size_t capacity);

typedef struct {
    Com_Cvars cvars;
    Com_CommandBuffer commands;
    Com_Filesystem files;
    const char *defaults_directory; /* borrowed through shutdown */
    char console[COM_CONSOLE_LINES][COM_COMMAND_TEXT];
    size_t console_line;
    bool defer_console_log;
    bool running;
    bool quit_saved;
    /* Every Com_Print line also goes here when set (the in game console keeps its own unbounded scrollback). */
    void (*print_sink)(void *context, const char *message);
    void *print_context;
} Com_Context;
bool Com_Init(Com_Context *common, const char *data_directory, const char *defaults_directory);
bool Com_InitWithDefaults(Com_Context *common, const char *data_directory,
                          const char *defaults_directory, const char *embedded_defaults, bool defer_console_log);
void Com_Print(Com_Context *common, const char *message);
/* Print the retained startup messages and resume logging each message as it arrives. */
void Com_FlushConsole(Com_Context *common);
/* Save archived settings once, stop queued commands, and report persistence failure. */
bool Com_Quit(Com_Context *common);
void Com_Shutdown(Com_Context *common);
/* Writes the archived variables to <name> under the base directory (the config is engine state, not a pack file). */
bool Com_WriteConfig(Com_Context *common, const char *name);

/* Quake III style command line: `+set <cvar> <value>` and `+exec <file>`, kept in command line order. They run
 * only for this run: the archive written by Com_WriteConfig keeps the values the variables had before them. */
enum { COM_RUN_ITEMS = 32 };
typedef struct {
    bool exec;
    const char *name, *value; /* borrowed from argv; value is unused for exec */
} Com_RunItem;
typedef struct {
    Com_RunItem items[COM_RUN_ITEMS];
    size_t count;
} Com_RunLine;
/* Splits argv (argv[0] skipped) into the `+` items and the rest. `rest` needs room for argc entries and receives
 * argv[0] first. False with a line in `error` for a `+` word that is unknown, short of arguments or too many. */
bool Com_RunLineParse(Com_RunLine *line, int argc, char **argv, char **rest, int *rest_argc, char *error,
                      size_t capacity);
/* Runs the items after the startup configs. False with a line in `error` naming every unknown cvar, or the
 * cvar that refused its value, or the config that is missing. The caller exits 2 and does not write the config. */
bool Com_RunLineApply(Com_Context *common, const Com_RunLine *line, char *error, size_t capacity);
#endif
