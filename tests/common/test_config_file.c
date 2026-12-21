/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 2: the user's settings in config.cfg. A save writes the archived variables as seta lines and the controls store as
 * ctl, padcfg and padbind lines. A new context that executes the file at start gets every value back, an Options session
 * stages its changes and writes only when they differ, and the base version and the mod are read from the file before the
 * game starts. Each case runs on its own folder under the sandbox the test is given. */
#include "../../code/qcommon/com_config.h"
#include "../../code/qcommon/com_config_controls.h"
#include "../../code/input/in_controls.h"
#include "../test_check.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static const char *root;

static const char *Path(const char *folder, const char *leaf)
{
    static char path[8][4300];
    static unsigned next;
    char *out = path[next++ % 8];
    snprintf(out, sizeof path[0], "%s/%s/%s", root, folder, leaf);
    return out;
}

static char *Get(const char *path)
{
    static char text[1 << 16];
    FILE *file = fopen(path, "rb");
    size_t length = 0;
    if (file) {
        length = fread(text, 1, sizeof text - 1, file);
        fclose(file);
    }
    text[length] = '\0';
    return file ? text : NULL;
}

static void Put(const char *path, const char *text)
{
    FILE *file = fopen(path, "wb");
    Test_Check(file != NULL, "write a fixture");
    fputs(text, file);
    fclose(file);
}

static bool Brightness(void *context, const char *value)
{
    (void)context;
    char *end = NULL;
    const long number = strtol(value, &end, 10);
    return end != value && !*end && number >= 0 && number <= 100;
}

/* A start: the folder, the variables a game registers, the control commands, and the queue the start runs. */
static void Start(Com_Context *common, const char *folder)
{
    char directory[4300];
    snprintf(directory, sizeof directory, "%s/%s", root, folder);
    mkdir(directory, 0755);
    Test_Check(Com_InitWithDefaults(common, directory, directory, "echo defaults", true), "start a context");
    Test_Check(Com_CvarRegister(&common->cvars, "r_brightness", "50", COM_CVAR_ARCHIVE) &&
                   Com_CvarSetValidator(&common->cvars, "r_brightness", Brightness, NULL) &&
                   Com_CvarRegister(&common->cvars, "g_baseVersion", "", COM_CVAR_ARCHIVE) &&
                   Com_CvarRegister(&common->cvars, "r_showFps", "0", COM_CVAR_ARCHIVE) &&
                   Com_ConfigControlsInit(common),
               "register the variables and the control commands");
    Com_CommandExecute(&common->commands, COM_COMMAND_QUEUE);
}

static const char *Value(const Com_Context *common, const char *name)
{
    const Com_Cvar *var = Com_CvarFind(&common->cvars, name);
    return var ? var->value : "";
}

static void Defaults(void)
{
    N64cControlSettings store;
    char why[128];
    N64cControls_Defaults(&store);
    Test_Check(IN_ControlsSet(&store, why, sizeof why), "the live store takes the factory values");
}

static void Saving(void)
{
    Com_Context common;
    Defaults();
    Start(&common, "save");
    Test_Check(!strcmp(Value(&common, "r_brightness"), "50"), "a first start keeps every default");
    Test_Check(Com_CvarSet(&common.cvars, "r_brightness", "70") && Com_CvarSet(&common.cvars, "g_baseVersion", "us-rev1") &&
                   Com_CvarRegister(&common.cvars, "unlisted", "", COM_CVAR_ARCHIVE) &&
                   Com_CvarSet(&common.cvars, "unlisted", "a \"quoted\" word"),
               "change settings");
    N64cControlSettings store;
    IN_ControlsGet(&store);
    store.mouse.sensitivity = 150;
    N64cStoredPad *pad = N64cControls_TouchPad(&store, "pad:0300abcd:1");
    Test_Check(pad != NULL, "a stored pad");
    pad->player = 2;
    snprintf(pad->bindings, sizeof pad->bindings, "vPad");
    char why[128];
    Test_Check(IN_ControlsSet(&store, why, sizeof why), "change the controls");

    Test_Check(Com_WriteConfig(&common, COM_CONFIG), "save through the common layer");
    const char *text = Get(Path("save", COM_CONFIG));
    Test_Check(text && strstr(text, "seta r_brightness \"70\"\n") && strstr(text, "seta g_baseVersion \"us-rev1\"\n") &&
                   strstr(text, "seta unlisted \"a \\\"quoted\\\" word\"\n") && strstr(text, "ctl mouse sensitivity 150\n") &&
                   strstr(text, "padcfg \"pad:0300abcd:1\" 2 ") && strstr(text, "padbind \"pad:0300abcd:1\" vPad\n"),
               "config.cfg holds the variables and the controls as lines");
    Test_Check(!Get(Path("save", "settings.json")), "no settings.json is written");
    Com_Shutdown(&common);

    /* The next start runs the file: the values come back, including a variable no table names. */
    Defaults();
    Start(&common, "save");
    IN_ControlsGet(&store);
    Test_Check(!strcmp(Value(&common, "r_brightness"), "70") && !strcmp(Value(&common, "g_baseVersion"), "us-rev1") &&
                   !strcmp(Value(&common, "unlisted"), "a \"quoted\" word") && store.mouse.sensitivity == 150 &&
                   store.pad_count == 1 && store.pads[0].player == 2 && !strcmp(store.pads[0].bindings, "vPad"),
               "the next start restores every value");
    Com_Shutdown(&common);
}

static void Missing(void)
{
    Com_Context common;
    char directory[4300];
    Defaults();
    Start(&common, "missing");
    snprintf(directory, sizeof directory, "%s/missing/deeper/user", root);
    snprintf(common.files.root, sizeof common.files.root, "%s", directory);
    Test_Check(Com_ConfigSave(&common) && Get(Path("missing/deeper/user", COM_CONFIG)),
               "a save makes the user folder that is not there yet");
    snprintf(common.files.root, sizeof common.files.root, "%s", Path("missing", "blocker"));
    Put(common.files.root, "a file where the folder should be");
    Test_Check(!Com_ConfigSave(&common) && strstr(common.console[(common.console_line - 1) % COM_CONSOLE_LINES], "Cannot save"),
               "a save that cannot be written says so");
    common.files.root[0] = '\0';
    Test_Check(!Com_ConfigSave(&common), "a save with no user folder fails");
    Com_Shutdown(&common);
}

static void Damaged(void)
{
    Com_Context common;
    Defaults();
    mkdir(Path("damaged", ""), 0755);
    Put(Path("damaged", COM_CONFIG), "seta r_brightness \"900\"\nseta r_showFps \"1\"\nctl mouse sensitivity 99999\nctl mouse invert_y 1\n");
    Start(&common, "damaged");
    N64cControlSettings store;
    IN_ControlsGet(&store);
    Test_Check(!strcmp(Value(&common, "r_brightness"), "50") && !strcmp(Value(&common, "r_showFps"), "1"),
               "a value the variable refuses is dropped and the rest are kept");
    Test_Check(store.mouse.sensitivity == 80 && store.mouse.invert_y == 1, "a control line out of range is dropped and the rest are kept");
    Com_Shutdown(&common);
}

static void Session(void)
{
    Com_Context common;
    Defaults();
    Start(&common, "session");
    Test_Check(Com_ConfigSave(&common), "write a first config.cfg");
    const char *saved = Get(Path("session", COM_CONFIG));
    char before[1 << 12];
    snprintf(before, sizeof before, "%s", saved);

    Com_ConfigStage();
    Com_ConfigKeep(&common);
    Test_Check(!Com_ConfigDirty(&common), "nothing is dirty at the start of a session");
    Test_Check(Com_CvarSet(&common.cvars, "r_brightness", "10") && Com_ConfigDirty(&common), "a change is dirty");
    Test_Check(Com_ConfigSave(&common) && !strcmp(Get(Path("session", COM_CONFIG)), before),
               "a save while staging writes nothing");
    Test_Check(Com_ConfigRestore(&common) && !strcmp(Value(&common, "r_brightness"), "50") && !Com_ConfigDirty(&common),
               "restore puts the saved value back");
    Test_Check(Com_CvarSet(&common.cvars, "r_brightness", "20") && Com_ConfigSave(&common) && Com_ConfigCommit(&common),
               "yes writes what was owed");
    Test_Check(strstr(Get(Path("session", COM_CONFIG)), "seta r_brightness \"20\"\n"), "and config.cfg holds it");

    Com_ConfigStage();
    Com_ConfigKeep(&common);
    Test_Check(Com_CvarSet(&common.cvars, "r_brightness", "30") && Com_ConfigSave(&common), "stage another change");
    Com_ConfigDiscard(&common);
    Test_Check(!strcmp(Value(&common, "r_brightness"), "20") && strstr(Get(Path("session", COM_CONFIG)), "\"20\""),
               "no puts the saved value back and writes nothing");

    Com_ConfigStage();
    Com_ConfigKeep(&common);
    const char *before_commit = Get(Path("session", COM_CONFIG));
    snprintf(before, sizeof before, "%s", before_commit);
    Test_Check(Com_ConfigSave(&common) && Com_ConfigCommit(&common) && !strcmp(Get(Path("session", COM_CONFIG)), before),
               "go back with nothing changed writes nothing");
    Com_Shutdown(&common);
}

static void Chosen(void)
{
    char id[64];
    mkdir(Path("chosen", ""), 0755);
    char directory[4300];
    snprintf(directory, sizeof directory, "%s/chosen", root);
    Test_Check(!Com_ConfigBaseVersion(directory, id, sizeof id) && !id[0], "no file chooses no base version");
    Put(Path("chosen", COM_CONFIG), "seta r_showFps \"1\"\nseta g_baseVersion \"de\"\nseta fs_game \"mymod\"\n");
    Test_Check(Com_ConfigBaseVersion(directory, id, sizeof id) && !strcmp(id, "de"), "the saved base version is read");
    Test_Check(Com_ConfigMod(directory, id, sizeof id) && !strcmp(id, "mymod"), "and the saved mod");
    Test_Check(!Com_ConfigBaseVersion(directory, id, 2) && !id[0], "a value that does not fit is refused");
    Put(Path("chosen", COM_CONFIG), "seta g_baseVersion \"\"\nseta fs_game \"a\\\\b\"\n");
    Test_Check(!Com_ConfigBaseVersion(directory, id, sizeof id) && !Com_ConfigMod(directory, id, sizeof id),
               "an empty value and an escaped one choose nothing");
    Test_Check(!Com_ConfigMod(NULL, id, sizeof id) && !Com_ConfigMod(directory, NULL, 0), "bad arguments choose nothing");
}

int main(int argc, char **argv)
{
    Test_Check(argc == 2, "provide a sandbox folder");
    root = argv[1];
    char folder[4300];
    const char *const cases[] = {"save", "missing", "damaged", "session", "chosen"};
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        snprintf(folder, sizeof folder, "%s/%s", root, cases[i]);
        mkdir(folder, 0755);
        snprintf(folder, sizeof folder, "%s/%s/%s", root, cases[i], COM_CONFIG);
        remove(folder);
    }
    Saving();
    Missing();
    Damaged();
    Session();
    Chosen();
    puts("config file passed.");
    return 0;
}
