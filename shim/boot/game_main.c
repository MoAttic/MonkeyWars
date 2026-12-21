/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The game executable: the user tree and its assets check (first run: the ROM dialog and extraction), then the
 * original C boots from the extracted cart. Project facts and link bindings are generated from the input manifest;
 * no guest code, data layout or hardware address is inferred here. */
#define _GNU_SOURCE
#ifdef RAGE_NATIVE_RELEASE_AUDIO
#include "audio/s_audio_runtime.h"
#endif
#include "../../code/debug/dbg_prof.h"
#include "../../code/debug/dbg_public.h"
#include "boot.h"
#include "image_padding.h"
#include "frame.h"
#include "frame_rig.h"
#include "start_options.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_cart_plan.h"
#include "packaging/native/inst_shimmy.h"
#include "packaging/native/inst_portable.h"
#include "packaging/native/inst_texture_pack.h"
#include "../../code/qcommon/pack_mods.h"
#include "../../code/qcommon/com_config.h"
#include "qcommon/com_fs.h"
#include "qcommon/com_sha256.h"
#include "qcommon/com_threads.h"
#include "renderer/r_imagecache.h"
#include "sys/sys_crash.h"
#include "sys/sys_public.h"
#include "../../code/input/in_input.h"
#include "../core/n64c_internal.h"
#include "ui/ui_menu.h"
#include "renderer/r_model_capture.h"
#include "renderer/r_sources.h"
#include "ui/ui_filter.h"
#include "../core/n64c_memory.h"
#include "../core/pack_cart.h"
#include "../core/boot_system.h"
#include "../core/sys_wake.h"
#include "os/n64c_host.h"
#include "sched_glue.h"
#include "trace.h"
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_video.h>
#include <errno.h>
#ifdef _WIN32
#include <direct.h> /* Before the POSIX compatibility macros for mkdir. */
#endif
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "packaging/native/inst_layout.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/file.h>
#endif

#ifdef _WIN32
typedef HANDLE PackLock;
static PackLock pack_lock_open(const char *path)
{
    return CreateFileA(path,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
}
static bool pack_lock_ok(PackLock lock) { return lock!=INVALID_HANDLE_VALUE; }
static int pack_lock_acquire(PackLock lock) { (void)lock; return 0; }
static void pack_lock_close(PackLock lock) { if (lock!=INVALID_HANDLE_VALUE) CloseHandle(lock); }
#else
typedef int PackLock;
static PackLock pack_lock_open(const char *path) { return open(path,O_CREAT|O_RDWR|O_CLOEXEC,0600); }
static bool pack_lock_ok(PackLock lock) { return lock>=0; }
static int pack_lock_acquire(PackLock lock) { return flock(lock,LOCK_EX); }
static void pack_lock_close(PackLock lock) { if (lock>=0) close(lock); }
#endif

/* 3: game data missing or a ROM refused. */
enum { EXIT_RUNTIME = 1, EXIT_USAGE = 2, EXIT_USER = 3, EXIT_PROGRAM_TREE = 4 };

/* The debug flavour's function replay (replay_boot.c, `decomp behave --replay`): 1 with its result when it ran the recorded
 * function calls on the loaded image instead of booting. */
int native_replay_boot(int *result);

typedef struct {
    const char *rom, *user_dir, *pak, *cpak;
    const char *roms[16];
    size_t rom_count;
    const char *remove_carts[16];
    size_t remove_count;
    bool frag_tag_fix;
    bool play;
    bool portable;                   /* --portable: settings, saves and packs beside the executable */
    InstI18nLocale *locale;          /* the languages the menu can show: the files of i18n/ and the mod's */
    bool has_german;
    char base_choice[16];            /* the cart id the options screen saved, empty for automatic */
    const InstDump *carts[16];       /* the carts of the active set, in catalogue order */
    size_t cart_count;
    int fps_unlock, window_set;
    int no_dialog, verify_assets, extract_only, offscreen, version, help;
    u32 retrace, fb_w, fb_h, out_w, out_h;
} Options;

static void message(bool dialogs,bool error,const char *title,const char *text)
{
    fprintf(stderr,"%s\n%s\n",title,text);
    fflush(stderr);
    if (dialogs)
        (void)SDL_ShowSimpleMessageBox(error ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_INFORMATION,title,text,NULL);
}

static void usage(FILE *out, const char *name)
{
    fprintf(out,
            "usage: %s [--rom PATH] [--user-dir PATH] [--no-dialog] [--verify-assets] [--extract-only]\n"
            "          [--window WxH] [--fb WxH] [--retrace N] [--offscreen] [--pak on|off] [--cpak off|PATH] [--version]\n"
            "  --portable        keep settings, saves and extracted packs in the user folder beside the executable (or leave a\n"
            "                    portable.txt there); a ROM beside the executable is extracted on the first launch\n"
            "  --rom PATH        install this cartridge set; repeat for each ROM permutation to keep active\n"
            "  --remove-cart ID  remove a cartridge pack; repeat to remove several\n"
            "  --play            launch the active set, or launch after installing a new set\n"
            "  --user-dir PATH   user folder (assets, saves, config, logs) instead of the default one\n"
            "  --no-dialog       never open a message box; explain on stderr and exit 3\n"
            "  --verify-assets   check the extracted game data and exit (0 ok, 3 missing or damaged)\n"
            "  --extract-only    prepare the game data and exit without starting the game\n"
            "  --window WxH      window size (default 640x480); with --retrace, the offscreen window size\n"
            "  --fb WxH          the game's framebuffer size (default 284x222)\n"
            "  --retrace N       run offscreen to retrace N and log the scheduler trace hashes\n"
            "  --offscreen       run without a visible window\n"
            "  (the options screen, opened with L+R or F1 in the game's main and pause menus, changes window mode, size, frame-rate unlock and\n"
            "   render scale for the run; nothing is kept between runs)\n"
            "  --fps-unlock      draw extra pictures between game frames (matrices interpolated) and present as fast as the host\n"
            "                    allows; the game's timing, audio and input are unchanged\n"
            "  --cpak off|default|PATH   Controller Pak file, a 32 KiB .mpk or a DexDrive .n64 (default: controller-pak.mpk in the user folder\n"
            "                    beside settings.json, or controller-pak.n64 there when only that exists; off with --retrace); off disables it\n"
            "  --pak on|off      Expansion Pak: 8 MB RDRAM (on) or the 4 MB console (off); default is the version's own\n"
            "exit: 0 ok, 1 runtime failure, 2 usage, 3 game data missing or ROM refused, 4 broken install\n",
            name);
}

static int positive(const char *text,u32 *value)
{
    char *end;
    errno=0;
    unsigned long parsed=text ? strtoul(text,&end,10) : 0;
    if (!text || errno || !*text || *end || *text=='-' || !parsed || parsed>(unsigned long)INT32_MAX) return 0;
    *value=(u32)parsed;
    return 1;
}

static int count(const char *text,u32 *value)
{
    char *end;
    errno=0;
    unsigned long parsed=strtoul(text,&end,10);
    if (errno || !*text || *end || *text=='-' || !parsed || parsed>UINT32_MAX) return 0;
    *value=(u32)parsed;
    return 1;
}

static int size_pair(const char *text,u32 *w,u32 *h)
{
    char a[16],b[16];
    const char *x=text ? strchr(text,'x') : NULL;
    if (!x || (size_t)(x-text)>=sizeof a || strlen(x+1)>=sizeof b) return 0;
    memcpy(a,text,(size_t)(x-text));
    a[x-text]=0;
    snprintf(b,sizeof b,"%s",x+1);
    return positive(a,w) && positive(b,h);
}

static int parse(int argc,char **argv,Options *o)
{
    *o=(Options){.fb_w=284,.fb_h=222,.out_w=640,.out_h=480};
    for (int i=1;i<argc;i++) {
        const char *arg=argv[i],*value=i+1<argc ? argv[i+1] : NULL;
        if (!strcmp(arg,"--no-dialog")) o->no_dialog=1;
        else if (!strcmp(arg,"--verify-assets")) o->verify_assets=1;
        else if (!strcmp(arg,"--extract-only")) o->extract_only=1;
        else if (!strcmp(arg,"--offscreen")) o->offscreen=1;
        else if (!strcmp(arg,"--fps-unlock")) o->fps_unlock=1;
        else if (!strcmp(arg,"--version")) o->version=1;
        else if (!strcmp(arg,"--help") || !strcmp(arg,"-h")) o->help=1;
        else if (!strcmp(arg,"--play")) o->play=true;
        else if (!strcmp(arg,"--portable")) o->portable=true;
        else if (!strcmp(arg,"--rom") && value && o->rom_count<sizeof o->roms/sizeof o->roms[0])
            { o->rom=value;o->roms[o->rom_count++]=value;i++; }
        else if (!strncmp(arg,"--rom=",6) && arg[6] && o->rom_count<sizeof o->roms/sizeof o->roms[0])
            { o->rom=arg+6;o->roms[o->rom_count++]=arg+6; }
        else if (!strcmp(arg,"--remove-cart") && value && o->remove_count<sizeof o->remove_carts/sizeof o->remove_carts[0])
            { o->remove_carts[o->remove_count++]=value;i++; }
        else if (!strncmp(arg,"--remove-cart=",14) && arg[14] && o->remove_count<sizeof o->remove_carts/sizeof o->remove_carts[0])
            { o->remove_carts[o->remove_count++]=arg+14; }
        else if (!strcmp(arg,"--user-dir") && value) { o->user_dir=value;i++; }
        else if (!strncmp(arg,"--user-dir=",11) && arg[11]) { o->user_dir=arg+11; }
        else if (!strcmp(arg,"--pak") && value) { o->pak=value;i++; }
        else if (!strncmp(arg,"--pak=",6) && arg[6]) { o->pak=arg+6; }
        else if (!strcmp(arg,"--cpak") && value) { o->cpak=value;i++; }
        else if (!strncmp(arg,"--cpak=",7) && arg[7]) { o->cpak=arg+7; }
        else if (!strcmp(arg,"--retrace") && value) {
            if (!count(value,&o->retrace)) {
                fprintf(stderr,"%s: --retrace takes a positive count\n",argv[0]);
                return 0;
            }
            i++;
        } else if ((!strcmp(arg,"--window") || !strcmp(arg,"--fb")) && value) {
            int fb=!strcmp(arg,"--fb");
            if (!size_pair(value,fb ? &o->fb_w : &o->out_w,fb ? &o->fb_h : &o->out_h)) {
                fprintf(stderr,"%s: %s takes WIDTHxHEIGHT (positive integers)\n",argv[0],arg);
                return 0;
            }
            if (!fb) o->window_set=1;
            i++;
        } else if (arg[0]!='-') {
            fprintf(stderr,"%s: the ROM is now passed with --rom PATH (see --help)\n",argv[0]);
            return 0;
        } else {
            fprintf(stderr,"%s: unknown or incomplete option %s (see --help)\n",argv[0],arg);
            return 0;
        }
    }
    u32 ram;
    if (!n64c_parse_pak(o->pak,0,&ram)) {
        fprintf(stderr,"%s: --pak takes on or off\n",argv[0]);
        return 0;
    }
    if (o->rom_count && o->remove_count) {
        fprintf(stderr,"%s: use --rom to replace the set or --remove-cart to remove cartridges\n",argv[0]);
        return 0;
    }
    return 1;
}

/* stderr also goes to <user>/logs/<game>.log (os/n64c_host.h: nothing is lost when this process dies). */
static void tee_log(const char *user,const char *name)
{
    char logs[INST_PATH],path[INST_PATH];
    if (snprintf(logs,sizeof logs,"%s/logs",user)>=(int)sizeof logs ||
        snprintf(path,sizeof path,"%s/%s.log",logs,name)>=(int)sizeof path)
        return;
    inst_log_rotate(logs,name,5);
    n64c_host_tee_stderr(path);
}

/* The session context the crash bundle's log tail carries (sys/sys_crash.h). */
static void refresh_peripherals_snapshot(void)
{
    char buf[8192];
    size_t used=0;
    int n=snprintf(buf+used,sizeof buf-used,"Input:\n");
    if (n>0) used+=(size_t)n<sizeof buf-used ? (size_t)n : sizeof buf-used-1;
    used+=IN_FormatPeripherals(buf+used,sizeof buf-used);

    n=snprintf(buf+used,sizeof buf-used,"Audio:\n");
    if (n>0) used+=(size_t)n<sizeof buf-used ? (size_t)n : sizeof buf-used-1;
#ifdef RAGE_NATIVE_RELEASE_AUDIO
    used+=S_AudioFormatStatus(buf+used,sizeof buf-used);
#else
    n=snprintf(buf+used,sizeof buf-used,"  Device: SDL default playback\n");
    if (n>0) used+=(size_t)n<sizeof buf-used ? (size_t)n : sizeof buf-used-1;
#endif

    n=snprintf(buf+used,sizeof buf-used,"Display & GPU:\n");
    if (n>0) used+=(size_t)n<sizeof buf-used ? (size_t)n : sizeof buf-used-1;
    const char *driver=SDL_GetCurrentVideoDriver();
    if (driver && driver[0]) {
        n=snprintf(buf+used,sizeof buf-used,"  SDL Video Driver: %s\n",driver);
        if (n>0) used+=(size_t)n<sizeof buf-used ? (size_t)n : sizeof buf-used-1;
    }
    used+=n64c_boot_frame_format_display(n64c_boot_frame_renderer(),buf+used,sizeof buf-used);
    Sys_CrashSetPeripherals(buf);
}

static void on_input_telemetry_event(const char *step_event)
{
    if (step_event && step_event[0]) Sys_CrashRecordStep(step_event);
    refresh_peripherals_snapshot();
}

/* The program entry (game_entry.c, android_game.c) installed Shimmy's capture. This run adds the session context and the
 * hang watchdog: no frame of the frame loop for 30 seconds, or what the debug flavour sets. */
static void crash_watch(const Options *o)
{
    const N64cCrashTelemetryHooks hooks={
        .set_activity=Sys_CrashSetActivity,
        .record_step=Sys_CrashRecordStep,
        .refresh_peripherals=refresh_peripherals_snapshot,
        .frame_done=Sys_CrashFrame,
    };
    n64c_boot_frame_set_telemetry(&hooks);
    IN_SetEventHook(on_input_telemetry_event);
    if (native_runon_requested && native_runon_requested()) {
        Sys_CrashUninstall();
        return;
    }
    Sys_CrashWatchHangs(n64c_crash_hang_seconds(30),n64c_host_traced);
    Sys_CrashSetStage(Sys_VideoStage);
    Boot_SetThreadArm(Sys_CrashArmThread);
    Sys_CrashArmThread();
    Sys_CrashSetActivity("starting up");
    char step[128];
    (void)o;
    snprintf(step,sizeof step,"Started %s",inst_game.product);
    Sys_CrashRecordStep(step);
}

/* The seam's host side for this program when the embedding host bound none: no archive, so no stored options (the flags and
 * environment seed them) and a request that only takes the display to the window. */
static bool boot_settings_load(void *context,MwuiOptions *options)
{
    (void)context;(void)options;
    return false;
}
static bool boot_settings_request(void *context,const MwuiOptions *requested,MwuiOptions *effective,char *error,size_t capacity)
{
    (void)context;
    MwuiOptions prior;
    options_now(&prior);
    if (!n64c_display_apply(&requested->display,&effective->display,error,capacity)) return false;
    if (n64c_presentation_apply(&requested->presentation,&effective->presentation,error,capacity)) return true;
    DisplaySettings restored;
    char restore_error[256];
    if (!n64c_display_apply(&prior.display,&restored,restore_error,sizeof restore_error))
        snprintf(error,capacity,"settings: native restoration failed");
    return false;
}
static void boot_settings_observe(void *context,const MwuiOptions *realized)
{
    (void)context;(void)realized;
}
/* The same for the controls: nothing stored, so the factory table stays, and an edit lasts the run. */
static bool boot_controls_load(void *context,NativeBinds *binds)
{
    (void)context;(void)binds;
    return false;
}
static bool boot_controls_request(void *context,const NativeBinds *requested,char *error,size_t capacity)
{
    (void)context;(void)requested;(void)error;(void)capacity;
    return true;
}

typedef struct {
    const char *reference, *label;
    u32 start, bytes;
    bool packed;
} PackResource;

static const PackResource de_resources[] = {
#include "de_resource_map.inc"
};
static const PackResource eu_resources[] = {
#include "eu_resource_map.inc"
};
static const PackResource eu_x_resources[] = {
#include "eu_x_resource_map.inc"
};

/* Everything boot knows about a cartridge version, in one row per dump id. The compiled base (us-rev1) is the cart the
 * build's own layout is written for, so it has no resource table of its own; every other cart registers its table. A
 * cart with no row cannot boot: boot_cart() stops on it rather than falling to another version's tables. */
typedef struct {
    const char *id,*label;
    const PackResource *resources;
    size_t resource_count;
    bool compiled_base;    /* the build's layout is this cart's */
    bool censored;         /* the German edition: models the others show are censored */
} CartProfile;
static const CartProfile cart_profiles[]={
    {.id="us-rev1",.label="USA V1.1",.compiled_base=true},
    {.id="us",.label="USA V1.0"},
    {.id="eu",.label="EUROPE",.resources=eu_resources,.resource_count=sizeof eu_resources/sizeof eu_resources[0]},
    {.id="eu-x",.label="EUROPE MULTI",.resources=eu_x_resources,
     .resource_count=sizeof eu_x_resources/sizeof eu_x_resources[0]},
    {.id="de",.label="GERMANY",.resources=de_resources,.resource_count=sizeof de_resources/sizeof de_resources[0],
     .censored=true},
};
static const CartProfile *cart_profile(const InstDump *dump)
{
    for (size_t i=0;dump && i<sizeof cart_profiles/sizeof cart_profiles[0];i++)
        if (!strcmp(cart_profiles[i].id,dump->id)) return &cart_profiles[i];
    return NULL;
}
static const CartProfile *boot_cart(const InstDump *dump)
{
    const CartProfile *profile=cart_profile(dump);
    if (!profile) {
        fprintf(stderr,"boot-input: no cartridge profile for %s\n",dump ? dump->id : "(none)");
        _Exit(EXIT_RUNTIME);
    }
    return profile;
}

/* Hash the same snapshot that supplies the replacement bytes. The VFS path
 * may point at a mod and the installer checked the base before we opened it. */
static u8 *read_verified_base(const InstAssets *assets,u32 bytes)
{
    char path[INST_PATH],digest[65];
    int length=snprintf(path,sizeof path,"%s/%s",assets->dir,COM_FS_CART);
    const CartProfile *profile=cart_profile(assets->dump);
    if (!profile || !profile->compiled_base ||
        assets->dump->size!=bytes || length<0 || (size_t)length>=sizeof path)
        return NULL;
    FILE *file=fopen(path,"rb");
    if (!file) return NULL;
    u8 *image=malloc(bytes);
    bool complete=image && fread(image,1,bytes,file)==bytes && fgetc(file)==EOF && !ferror(file);
    fclose(file);
    if (complete) {
        Com_SHA256(image,bytes,digest);
        if (!strcmp(digest,assets->dump->sha256)) return image;
    }
    free(image);
    return NULL;
}

static void generate_boot_image(const NativeBootLoad *load)
{
    u8 *image=load->image;
    memset(image,0,load->bytes);
    switch (load->recipe) {
    case NATIVE_BOOT_NO_RECIPE:
        break;
    case NATIVE_BOOT_MENU_DIGITS:
        image[0]=' ';
        for (unsigned i=0;i<10;i++) image[4*(i+1)]=(u8)('0'+i);
        break;
    case NATIVE_BOOT_FORMAT_PADDING:
        memset(image,' ',16);
        memset(image+16,'0',16);
        break;
    case NATIVE_BOOT_PAK_SENTINEL:
        memset(image+24,0xff,4);
        break;
    case NATIVE_BOOT_HEX_LOWER:
    case NATIVE_BOOT_HEX_UPPER: {
        const unsigned letter=load->recipe==NATIVE_BOOT_HEX_LOWER ? 'a' : 'A';
        for (unsigned i=0;i<16;i++) image[i]=(u8)(i<10 ? '0'+i : letter+i-10);
        break;
    }
    }
}

static int register_boot_loads(const InstAssets *assets,const InstPack *pack,u32 rom_bytes)
{
    u8 *verified=NULL;
    int result=0;
    for (size_t i=0;i<n64c_boot_load_count;i++) {
        const NativeBootLoad *load=&n64c_boot_loads[i];
        const u32 prefix=load->raw_prefix_bytes;
        if (load->rom>rom_bytes || load->bytes>rom_bytes-load->rom ||
            (prefix && (prefix!=16 || load->kind!=N64C_RES_SWAP32 || load->fields ||
                !load->image || !load->verified_cart || load->ram==NATIVE_BOOT_ROM_ONLY ||
                load->recipe!=NATIVE_BOOT_NO_RECIPE || prefix>=load->bytes ||
                load->ram>n64c_boot_ram_bytes || load->bytes>n64c_boot_ram_bytes-load->ram ||
                ((load->rom|load->ram|(load->bytes-prefix))&3u)))) {
            result=-1;
        } else if (load->image) {
            if (load->recipe!=NATIVE_BOOT_NO_RECIPE) {
                generate_boot_image(load);
            } else {
                if (!pack && !verified) verified=read_verified_base(assets,rom_bytes);
                if (pack ? inst_pack_read(pack,load->rom,load->image,load->bytes)!=0 : !verified) {
                    if (pack)
                        fprintf(stderr,"boot-input: %s pack is missing initializer %s at 0x%x (%u bytes)\n",
                                inst_ragewars_pack_dump(pack)->id,load->symbol,load->rom,load->bytes);
                    else
                        fprintf(stderr,"boot-input: expected a complete verified US rev 1 base cartridge in %s\n",
                                assets->dir);
                    result=-1;
                } else {
                    if (!pack) memcpy(load->image,verified+load->rom,load->bytes);
                    if (load->kind!=N64C_RES_RAW)
                        result=Pack_ConvertBootImage(load->kind,load->fields,
                                                         load->image+prefix,load->bytes-prefix);
                }
            }
            if (!result) result=Pack_RegisterImage(load->rom,load->rom+load->bytes,load->image);
        } else {
            result=Pack_Register(load->rom,load->rom+load->bytes,load->kind,load->fields);
        }
        if (result!=0) {
            fprintf(stderr,"boot-input: invalid ROM layout %s\n",load->symbol);
            break;
        }
    }
    free(verified);
    return result;
}


#ifdef RAGE_NATIVE_RELEASE_AUDIO
/* The ROM address the build's own layout gives a named resource: the cart image on disk is the one this build was
 * compiled against, so its tables are where the manifest says. A missing name is a build defect, not a fallback. */
static u32 boot_resource_rom(const char *symbol)
{
    for (size_t i=0;i<n64c_boot_resource_count;i++)
        if (!strcmp(n64c_boot_resources[i].symbol,symbol)) return n64c_boot_resources[i].rom;
    fprintf(stderr,"boot-input: this build's layout has no resource %s\n",symbol);
    _Exit(EXIT_RUNTIME);
}
#endif

static int read_pack(void *context,u32 offset,void *out,u32 bytes)
{
    const int result=inst_pack_read(context,offset,out,bytes);
    if (result) {
        fprintf(stderr,"boot-input: %s pack has no mapping for 0x%x bytes at 0x%x\n",
                inst_ragewars_pack_dump(context)->id,bytes,offset);
        _Exit(EXIT_RUNTIME);
    }
    return result;
}

static int pack_range(void *context,size_t index,u32 *offset,u32 *bytes)
{
    size_t start, size;
    if (!inst_pack_range(context,index,&start,&size))
        return 0;
    *offset=(u32)start;
    *bytes=(u32)size;
    return 1;
}

typedef struct { N64cResKind kind; const char *fields; } ResourceLayout;
static bool mod_fits_layout(const void *bytes,uint32_t size,void *context)
{
    const ResourceLayout *layout=context;
    return Pack_LayoutFits(layout->kind,layout->fields,bytes,size);
}
/* A mod replacement is taken only when the resource's layout accepts its bytes (Mods_AddCartAsset asks first and says
 * why on a refusal), so registering the layout over the bytes the game will read cannot fail on the mod. */
static int register_mod_resource(const char *label,u32 lo,u32 hi,N64cResKind kind,const char *fields)
{
    const ResourceLayout layout={kind,fields};
    Mods_AddCartAsset(label,lo,hi-lo,mod_fits_layout,(void *)&layout);
    return Pack_Register(lo,hi,kind,fields);
}

static int register_pack_resources(const InstPack *pack,u32 rom_bytes,
                                   const PackResource *ranges,size_t range_count)
{
    const char *cart=inst_ragewars_pack_dump(pack)->id;
    for (size_t i=0;i<range_count;i++) {
        const PackResource *range=&ranges[i];
        const NativeBootLoad *same=range->packed ? n64c_boot_packed : n64c_boot_resources;
        const size_t count=range->packed ? n64c_boot_packed_count : n64c_boot_resource_count;
        N64cResKind kind=N64C_RES_UNTYPED;
        const char *fields=range->label;
        if (range->reference) {
            size_t match=0;
            while (match<count && strcmp(same[match].symbol,range->reference)) match++;
            if (match==count) {
                fprintf(stderr,"boot-input: %s resource %s needs layout %s\n",cart,range->label,range->reference);
                return -1;
            }
            kind=same[match].kind;
            if (kind!=N64C_RES_UNTYPED) fields=same[match].fields;
        }
        if (!range->bytes || range->start>rom_bytes || range->bytes>rom_bytes-range->start)
            return -1;
        int rc=range->packed ? Pack_RegisterPacked(range->start,range->start+range->bytes,kind,fields)
                             : register_mod_resource(range->label,range->start,range->start+range->bytes,kind,fields);
        if (rc) {
            fprintf(stderr,"boot-input: %s pack has invalid resource %s at 0x%x\n",
                    cart,range->label,range->start);
            return -1;
        }
    }
    return 0;
}

/* The typed fact of the RNC stream that starts at a ROM offset: the boot's packed table row. The world's textures and
 * sprites that live as PNG files have void original ranges (no RNC header to register), so their facts are looked up
 * here by the original offset and copied to the overlay range that now holds the unpacked block. */
static const NativeBootLoad *packed_fact(u32 rom)
{
    for (size_t i=0;i<n64c_boot_packed_count;i++)
        if (n64c_boot_packed[i].rom==rom) return &n64c_boot_packed[i];
    return NULL;
}

/* The installer's question for each stream of a world group before it turns the group into PNG files: is there a fact
 * to copy, and will a plain range of the unpacked block take it (a record graph with byte planes cannot, a ROM range
 * is converted piece by piece)? One entry that says no leaves its whole group raw. */
static bool world_fact_check(uint32_t rom,const uint8_t *block,size_t size,void *context)
{
    (void)context;
    const NativeBootLoad *fact=packed_fact(rom);
    if (!fact || size>UINT32_MAX) return false;
    if (fact->kind==N64C_RES_GRAPH) return Pack_LayoutFits(fact->kind,fact->fields,block,(u32)size)!=0;
    return fact->kind==N64C_RES_RAW;
}

/* Registers each overlay range with a copy of the typed fact of the stream it replaces. */
static int register_world_overlay(const InstWorldRange *ranges,size_t count,u32 rom_bytes)
{
    for (size_t i=0;i<count;i++) {
        const InstWorldRange *range=&ranges[i];
        const NativeBootLoad *fact=packed_fact(range->rom);
        if (!fact || range->lo<rom_bytes || range->hi<=range->lo ||
            Pack_Register(range->lo,range->hi,fact->kind,fact->kind==N64C_RES_RAW ? NULL : fact->fields)!=0) {
            fprintf(stderr,"boot-input: world overlay range 0x%x of the stream at 0x%x has no usable fact: extract the "
                    "game data again\n",range->lo,range->rom);
            return -1;
        }
    }
    return 0;
}

/* Whether the stream at a ROM offset is one the overlay replaced: its original range reads as zeros. */
static bool world_replaced(const InstWorldRange *ranges,size_t count,u32 rom)
{
    for (size_t i=0;i<count;i++)
        if (ranges[i].rom==rom) return true;
    return false;
}

/* The frame loop starts the game's input with the window and feeds it the window's events. */
static int input_start(void *window,int headless) { return IN_Start((SDL_Window *)window,headless); }
static void input_event(const void *event) { IN_Event((const SDL_Event *)event); }

/* The languages of the locale, as the language row lists them: the codes the g_language setting holds and their names. */
static void publish_languages(const InstI18nLocale *locale)
{
    const char *codes[LANGUAGES_MAX],*names[LANGUAGES_MAX];
    size_t count=inst_i18n_locale_count(locale);
    if (count>LANGUAGES_MAX) count=LANGUAGES_MAX;
    for (size_t i=0;i<count;i++) {
        codes[i]=inst_i18n_locale_code(locale,i);
        names[i]=inst_i18n_locale_name(locale,i);
    }
    languages_set(codes,names,count);
}

/* The world textures the installer wrote as PNG files, which the native material capture looks a texture up in. The
 * PNG reads and inflates run on the shared worker pool (R_ImageCache): a texture the capture asks for the first time
 * answers not yet, its material keeps the display list for that frame, and a later frame takes the decoded picture.
 * With com_workerThreads 0 the decode runs inside the ask, as it always did. */
static InstTexturePack *world_textures;
static R_ImageCache *world_images;

/* A lookup as the decode job carries it: the info bytes, whether a palette came, the two lengths, then the bytes. */
typedef struct {
    uint8_t info[4];
    uint8_t has_palette;
    uint64_t frame_size, palette_size;
} WorldTextureAsk;

static bool world_texture_decode(void *context,const unsigned char *input,size_t size,R_DecodedImage *out)
{
    WorldTextureAsk ask;
    if (size<sizeof ask) return false;
    memcpy(&ask,input,sizeof ask);
    if (ask.frame_size>size-sizeof ask || ask.palette_size!=size-sizeof ask-ask.frame_size) return false;
    const uint8_t *frame=input+sizeof ask,*palette=frame+ask.frame_size;
    const uint8_t *colours=ask.has_palette ? palette : NULL;
    InstWorldImage image;
    if (inst_texture_pack_image(context,ask.info,frame,(size_t)ask.frame_size,colours,(size_t)ask.palette_size,&image)) {
        static _Atomic unsigned misses; /* decodes run on the workers */
        if (atomic_fetch_add(&misses,1u)<8) /* the first textures with no PNG, with the keys they were looked up by */
            fprintf(stderr,"world-textures: no picture for format %u log2 %ux%u, frame %zu bytes key %016llx, "
                    "palette %zu bytes key %016llx\n",ask.info[0],ask.info[2],ask.info[3],(size_t)ask.frame_size,
                    (unsigned long long)inst_world_frame_key(ask.info,frame,(size_t)ask.frame_size),
                    colours ? (size_t)ask.palette_size : 0,
                    colours ? (unsigned long long)inst_world_palette_key(colours,(size_t)ask.palette_size) : 0ull);
        return false;
    }
    *out=(R_DecodedImage){image.width,image.height,image.rgba};
    return true;
}

static bool world_texture_lookup(void *user,const uint8_t info[4],const uint8_t *frame,size_t frame_size,
                                 const uint8_t *palette,size_t palette_size,uint32_t *width,uint32_t *height,uint8_t **rgba)
{
    (void)user;
    WorldTextureAsk ask;
    memset(&ask,0,sizeof ask);
    memcpy(ask.info,info,sizeof ask.info);
    ask.has_palette=palette!=NULL;
    ask.frame_size=frame_size;
    ask.palette_size=palette ? palette_size : 0;
    const R_ImagePart parts[3]={{&ask,sizeof ask},{frame,frame_size},{palette,(size_t)ask.palette_size}};
    R_DecodedImage image;
    if (R_ImageCacheRequest(world_images,parts,3,&image)!=R_IMAGE_READY) return false;
    *width=image.width;
    *height=image.height;
    *rgba=image.rgba;
    return true;
}

static void open_world_textures(const char *dir)
{
    /* The decodes of the old pack read it: they finish before it closes. */
    R_ImageCacheDestroy(world_images);
    world_images=NULL;
    inst_texture_pack_close(world_textures);
    world_textures=dir ? inst_texture_pack_open(dir) : NULL;
    if (world_textures && !(world_images=R_ImageCacheCreate(Com_ThreadsJobs(),world_texture_decode,world_textures))) {
        inst_texture_pack_close(world_textures);
        world_textures=NULL;
    }
    R_CaptureModelSetTextureLookup(world_textures ? world_texture_lookup : NULL,world_textures);
    if (world_textures)
        fprintf(stderr,"world-textures: %zu frames and %zu palettes from %s\n",inst_texture_pack_frames(world_textures),
                inst_texture_pack_palettes(world_textures),dir);
    else
        fprintf(stderr,"world-textures: no world texture files under %s, textured native draws keep their lists\n",
                dir ? dir : "(none)");
}

static int boot(const Options *o,const InstAssets *assets,InstPack *pack,const char *user)
{
    /* the guest triangle source count starts with the boot; the call also links its unit, which the gbi.h macros reach
     * only through weak references (renderer/r_sources.h) */
    R_SourceReset();
    /* the world textures lie in the folder of the pack in use: on the pack installer path the assets name none */
    open_world_textures(pack ? inst_pack_dir(pack) : assets->dir[0] ? assets->dir : NULL);
    const InstCartSelection base_cart={.dump=pack ? inst_ragewars_pack_dump(pack) : assets->dump};
    frag_tag_fix_set(pack ? o->frag_tag_fix : inst_cart_frag_tag_fix(&base_cart,1));
    frontend_cart_set(base_cart.dump->id);
    if (pack) {
        censored_models_set(!o->has_german ? CENSORED_NEED_DE :
            boot_cart(base_cart.dump)->censored ? CENSORED_BASE : UI_CENSORED_AVAILABLE);
        const char *ids[16],*labels[16];
        size_t running=0;
        for (size_t i=0;i<o->cart_count;i++) {
            ids[i]=o->carts[i]->id;
            labels[i]=boot_cart(o->carts[i])->label;
            if (o->carts[i]==base_cart.dump) running=i;
        }
        base_versions_set(ids,labels,o->cart_count,running);
        publish_languages(o->locale);
    } else {
        /* One cart straight from a ROM file: it is the only version, and the options pages still name it. */
        const char *id=base_cart.dump->id,*label=boot_cart(base_cart.dump)->label;
        base_versions_set(&id,&label,1,0);
    }
    if (pack) {
        fprintf(stderr,"boot-base: %s of",inst_ragewars_pack_dump(pack)->id);
        for (size_t i=0;i<o->cart_count;i++) fprintf(stderr," %s",o->carts[i]->id);
        fputc('\n',stderr);
    }
    const char *cart_path=pack ? NULL : assets->cart;
    long bytes=n64c_boot_rom_bytes;
    if (!pack) {
        FILE *cart=fopen(cart_path,"rb");
        if (!cart || fseek(cart,0,SEEK_END)!=0) {
            if (cart) fclose(cart);
            fprintf(stderr,"boot-input: cannot read the cart image %s\n",cart_path);
            return EXIT_RUNTIME;
        }
        bytes=ftell(cart);
        fclose(cart);
    }
    if (bytes<=0 || (unsigned long)bytes!=n64c_boot_rom_bytes) {
        fprintf(stderr,"boot-input: cart image extent differs from the project layout\n");
        return EXIT_RUNTIME;
    }
    char cpak[INST_PATH];
    const char *cpak_path=NULL;
    /* --cpak names the Controller Pak. Without it a play run uses the user folder's and a --retrace run none, so a
     * retrace run never depends on the user's saves (the --help line says so). */
    const char *cpak_choice=o->cpak ? o->cpak : o->retrace ? "off" : "default";
    if (!strcmp(cpak_choice,"default") || !cpak_choice[0]) {
        /* Canonical 32 KiB Controller Pak sits right beside settings.json in the user folder. */
        if (snprintf(cpak,sizeof cpak,"%s/controller-pak.mpk",user)>=(int)sizeof cpak) {
            fprintf(stderr,"boot-input: path too long\n");
            return EXIT_RUNTIME;
        }
        cpak_path=cpak;
        /* A DexDrive controller-pak.n64 beside the settings is used when no .mpk is there. */
        char dex[INST_PATH];
        if (access(cpak,F_OK) && snprintf(dex,sizeof dex,"%s/controller-pak.n64",user)<(int)sizeof dex && !access(dex,R_OK)) {
            memcpy(cpak,dex,strlen(dex)+1);
        }
    } else if (strcmp(cpak_choice,"off")) cpak_path=cpak_choice;
    size_t audio_table=0;
    IN_Config config={.rom_path=cart_path,.pak_path=cpak_path};
    n64c_init(&config);
    if (pack) {
        /* The game reads its menu resource stream from this cartridge offset (the literal of its
         * Cartridge_ReadChunksAndWait call in X_STDIO.c), and Pack_SetCartLayout below gives that read the
         * graphics product's size. So the pack's graphics product must start exactly there, and the audio table
         * right after it (DEFS.c reads the table offset through Pack_CartAudioTable). */
        enum { MENU_STREAM_CART_OFFSET=0x200000 };
        size_t graphics,graphics_bytes,audio_bytes;
        if (!inst_pack_range(pack,2,&graphics,&graphics_bytes) || graphics!=MENU_STREAM_CART_OFFSET ||
            !inst_pack_range(pack,3,&audio_table,&audio_bytes) || graphics+graphics_bytes!=audio_table) {
            fprintf(stderr,"boot-input: invalid graphics and audio products for %s\n",inst_ragewars_pack_dump(pack)->id);
            n64c_shutdown();
            return EXIT_RUNTIME;
        }
        Pack_SetReader(read_pack,pack_range,pack);
        Pack_SetCartLayout((u32)graphics_bytes+1,(u32)audio_table);
    }
    Pack_SetOverlay(Mods_ApplyCartAssets);
    const size_t descriptor_counts[]={n64c_boot_load_count,n64c_boot_resource_count,
                                      n64c_boot_packed_count,n64c_boot_rom_image_count};
    size_t descriptors=0;
    for (size_t i=0;i<sizeof descriptor_counts/sizeof *descriptor_counts;i++) {
        if (descriptor_counts[i]>SIZE_MAX-descriptors) {
            fprintf(stderr,"boot-input: ROM descriptor count overflow\n");
            n64c_shutdown();
            return EXIT_RUNTIME;
        }
        descriptors+=descriptor_counts[i];
    }
    if (Pack_Reserve(descriptors)!=0) {
        fprintf(stderr,"boot-input: cannot allocate %zu ROM descriptors\n",descriptors);
        n64c_shutdown();
        return EXIT_RUNTIME;
    }
    if (register_boot_loads(assets,pack,(u32)bytes)!=0) {
        n64c_shutdown();
        return EXIT_RUNTIME;
    }
    const CartProfile *cart=pack ? boot_cart(inst_ragewars_pack_dump(pack)) : NULL;
    const PackResource *regional_resources=cart ? cart->resources : NULL;
    const size_t regional_count=cart ? cart->resource_count : 0;
    if (regional_resources && register_pack_resources(pack,(u32)bytes,regional_resources,regional_count)) {
        n64c_shutdown();
        return EXIT_RUNTIME;
    }
    for (size_t i=0;!regional_resources && i<n64c_boot_resource_count;i++) {
        const NativeBootLoad *resource=&n64c_boot_resources[i];
        if (resource->raw_prefix_bytes || resource->rom>(u32)bytes || resource->bytes>(u32)bytes-resource->rom ||
            register_mod_resource(resource->symbol,resource->rom,resource->rom+resource->bytes,
                                  resource->kind,resource->fields)!=0) {
            fprintf(stderr,"boot-input: invalid ROM resource %s\n",resource->symbol);
            n64c_shutdown();
            return EXIT_RUNTIME;
        }
    }
    /* The world's textures and sprites held as PNG files: their original ranges read as zeros and the overlay holds the
     * unpacked blocks. */
    const size_t world_count=pack ? inst_pack_world_ranges(pack,NULL,0) : 0;
    InstWorldRange *world_ranges=world_count ? malloc(world_count*sizeof *world_ranges) : NULL;
    if (world_count && !world_ranges) {
        fprintf(stderr,"boot-input: cannot allocate %zu world overlay ranges\n",world_count);
        n64c_shutdown();
        return EXIT_RUNTIME;
    }
    if (world_ranges) {
        inst_pack_world_ranges(pack,world_ranges,world_count);
        fprintf(stderr,"boot-world: %zu entries in the overlay, %zu bytes decoded, pristine %s\n",world_count,
                inst_pack_overlay_bytes(pack),inst_pack_world_pristine(pack) ? inst_pack_world_pristine(pack) : "none");
    }
    for (size_t i=0;!regional_resources && i<n64c_boot_packed_count;i++) {
        const NativeBootLoad *stream=&n64c_boot_packed[i];
        if (world_replaced(world_ranges,world_count,stream->rom)) continue;
        if (stream->raw_prefix_bytes || stream->rom>(u32)bytes || stream->bytes>(u32)bytes-stream->rom ||
            Pack_RegisterPacked(stream->rom,stream->rom+stream->bytes,stream->kind,stream->fields)!=0) {
            fprintf(stderr,"boot-input: invalid RNC stream %s\n",stream->symbol);
            n64c_shutdown();
            return EXIT_RUNTIME;
        }
    }
    const int overlay_registered=register_world_overlay(world_ranges,world_count,(u32)bytes);
    free(world_ranges);
    if (overlay_registered) {
        n64c_shutdown();
        return EXIT_RUNTIME;
    }
    for (size_t i=0;i<n64c_boot_rom_image_count;i++) {
        const NativeBootRomImage *part=&n64c_boot_rom_image[i];
        if (part->rom>(u32)bytes || part->bytes>(u32)bytes-part->rom ||
            Pack_RegisterImage(part->rom,part->rom+part->bytes,n64c_boot_image_bytes+part->offset)!=0) {
            fprintf(stderr,"boot-input: invalid overlay data image at ROM 0x%08x\n",part->rom);
            n64c_shutdown();
            return EXIT_RUNTIME;
        }
    }
    u32 ram_bytes;
    n64c_parse_pak(o->pak,n64c_boot_ram_bytes,&ram_bytes);  /* parse() already refused any other text */
    N64cMemoryConfig memory={ram_bytes,(u32)bytes};
    if (!n64c_memory_open(&memory)) {
        fprintf(stderr,"boot-input: native address windows unavailable\n");
        n64c_shutdown();
        return EXIT_RUNTIME;
    }
    {   /* what the console's IPL3 leaves in RDRAM before the game: its 1 MiB boot copy of the ROM (oracle parity) */
        const u32 span=N64C_IPL3_ROM_START+N64C_IPL3_COPY_BYTES;
        const u32 want=(u32)bytes<span ? (u32)bytes : span;
        u8 *head=malloc(want);
        FILE *again=head && !pack ? fopen(cart_path,"rb") : NULL;
        u8 *ram=n64c_memory_ram(0,ram_bytes);
        int copied=-1;
        if (ram && head && (pack ? !read_pack(pack,0,head,want) : again && fread(head,1,want,again)==want))
            copied=Boot_Ipl3Copy(ram,ram_bytes,head,want);
        if (copied==0) {
            u32 entry=((u32)head[8]<<24)|((u32)head[9]<<16)|((u32)head[10]<<8)|head[11];
            const u32 start=entry&0x1fffffffu;
            const u32 copied_bytes=(want-N64C_IPL3_ROM_START)&~3u;
            const u8 *raw=head+N64C_IPL3_ROM_START;
            n64c_boot_image_padding(ram,raw,start,copied_bytes);
            for (size_t i=0;i<n64c_boot_load_count;i++) {
                const NativeBootLoad *load=&n64c_boot_loads[i];
                if (load->image && load->ram!=NATIVE_BOOT_ROM_ONLY)
                    n64c_boot_restore_edges(ram,raw,start,copied_bytes,load->ram,load->bytes);
            }
        }
        if (again) fclose(again);
        free(head);
        if (copied!=0) {
            fprintf(stderr,"boot-input: cannot copy the IPL3 boot image into RDRAM\n");
            n64c_shutdown();
            return EXIT_RUNTIME;
        }
    }
    NATIVE_PROFILE_START();
    for (size_t i=0;i<n64c_boot_image_count;i++) {
        const NativeBootImage *part=&n64c_boot_image[i];
        void *destination=n64c_memory_ram(part->ram,part->bytes);
        if (!destination) {
            fprintf(stderr,"boot-input: data image outside RDRAM at 0x%08x\n",part->ram);
            n64c_shutdown();
            return EXIT_RUNTIME;
        }
        memcpy(destination,n64c_boot_image_bytes+part->offset,part->bytes);
    }
#if __SIZEOF_POINTER__ > 4
    if (n64c_boot_callback_count && !n64c_callback_install(n64c_boot_callbacks,n64c_boot_callback_count)) {
        fprintf(stderr,"boot-input: cannot install %zu boot callbacks\n",n64c_boot_callback_count);
        n64c_shutdown();
        return EXIT_RUNTIME;
    }
#endif
    for (size_t i=0;i<n64c_boot_load_count;i++) {
        const NativeBootLoad *load=&n64c_boot_loads[i];
        if (load->ram==NATIVE_BOOT_ROM_ONLY) continue;
        void *destination=n64c_memory_ram(load->ram,load->bytes);
        int read_result=-1;
        if (destination && load->image) {
            memcpy(destination,load->image,load->bytes);
            read_result=0;
        } else if (destination && load->verified_cart && !pack) {
            char verified[INST_PATH];
            const int length=snprintf(verified,sizeof verified,"%s/%s",assets->dir,COM_FS_CART);
            if (length>=0 && (size_t)length<sizeof verified)
                read_result=Pack_ReadFrom(verified,load->rom,destination,load->bytes);
        } else
        if (destination)
            read_result=native_pi_read(load->rom,destination,load->bytes);
        if (read_result!=0) {
            fprintf(stderr,"boot-input: cannot load %s\n",load->symbol);
            n64c_shutdown();
            return EXIT_RUNTIME;
        }
    }
    if (n64c_boot_system.initialized) {
        Boot_SystemBind(&n64c_boot_system, ram_bytes);
    }
    int replay_result;
    if (native_replay_boot(&replay_result)) {
        n64c_shutdown();
        return replay_result;
    }
    const int live=!o->retrace;
    n64c_boot_frame_host(NULL,NULL,o->offscreen || !live);
    const N64cFrameInputHooks input={.start=input_start,.stop=IN_Stop,.event=input_event,.update=IN_Update,
                                     .pause=IN_BackgroundPause,.resume=IN_BackgroundResume};
    n64c_boot_frame_set_input(&input);
    MwuiOptions options;
    n64c_boot_load_options(&options,o->out_w,o->out_h,o->window_set || !live);
    if (!live) {
        options.display.fullscreen=WIN_WINDOWED;
        options.presentation.unlock=0;
        options.presentation.vsync=0;
        options.presentation.vrr=0;
    } else {
        if (o->fps_unlock) options.presentation.unlock=1;
        n64c_frame_rig_unlock(&options.presentation);
    }
    if (!n64c_boot_frame_start(o->fb_w,o->fb_h,ram_bytes,
                               options.display.width,options.display.height)) {
        fprintf(stderr,"boot-input: cannot configure native frame capture\n");
        n64c_shutdown();
        return EXIT_RUNTIME;
    }
    Sys_CrashSetGraphics(SDL_GetCurrentVideoDriver(),n64c_boot_frame_renderer());
    n64c_boot_frame_presentation(&options.presentation);
    n64c_boot_frame_advanced_video(&options.advanced_video);
    n64c_brightness_commit(options.brightness);
    UI_FilterSet(options.ui_smooth);
    n64c_boot_frame_options(&options);
    {
        static const char *const modes[]={"windowed","borderless","fullscreen"};
        const InstDump *boot_dump=pack ? inst_ragewars_pack_dump(pack) : assets->dump;
        char step[128];
        snprintf(step,sizeof step,"Booted ROM %s (%ux%u %s, scale %d%%)",
                 boot_dump && boot_dump->id ? boot_dump->id : "unknown",
                 options.display.width,options.display.height,
                 modes[options.display.fullscreen%3],options.display.render_scale);
        Sys_CrashRecordStep(step);
        Sys_CrashSetActivity("loading game");
    }
    n64c_game_scheduler_attach();
    if (Dbg_TraceInit) Dbg_TraceInit();
    if (native_runon_init) native_runon_init();
    fprintf(stderr,"boot-entry: original C\n");
    if (live) fprintf(stderr,"boot-step: original C\n");
    fflush(stderr);
#ifdef RAGE_NATIVE_RELEASE_AUDIO
    if (pack) S_AudioPrepareReader(read_pack,pack,(size_t)bytes,(u32)audio_table);
    else S_AudioPrepare(cart_path,boot_resource_rom("audio_section_table"));
#endif
    refresh_peripherals_snapshot();
    int result=n64c_boot_entry();
    const char *audio_warning=S_AudioWarning();
    if (audio_warning) {
        /* A missing playback device recovers automatically on hotplug: log without blocking startup behind a modal
         * dialog. Unrecoverable bank or mixer failures still alert desktop users. */
        const bool show_dialog=live && !o->no_dialog && !S_AudioWarningRecoverable();
        message(show_dialog,false,"Audio unavailable",audio_warning);
    }
    int ok=!result && (live ? n64c_boot_frame_live() : n64c_boot_frame_retrace(o->retrace,o->out_w,o->out_h));
    /* The frame loop is over and the host close below ends SDL. SDL_WaitThread does nothing for a thread SDL_Quit has already
     * forgotten, so the pool's workers and the hang watchdog join first, or their locks are freed under them. */
    Com_ThreadsShutdown();
    Sys_CrashWatchHangs(0,NULL);
#ifdef RAGE_NATIVE_RELEASE_AUDIO
    /* The device stops first: its callback and the players read guest memory, which the shutdown unmaps. */
    if (!S_AudioClose()) ok=0;
    n64c_boot_frame_close();
    n64c_shutdown();
    return ok ? 0 : 1;
#else
    const int rc=native_runon_end ? native_runon_end(ok ? 0 : 1) : ok ? 0 : 1;
    n64c_boot_frame_close();
    n64c_shutdown();
    return rc;
#endif
}

static void version(void)
{
    printf("%s\n",inst_game.version);
    for (size_t i=0;i<inst_game.dump_count;i++) {
        const InstDump *dump=&inst_game.dumps[i];
        if (dump->supported) printf("supports %s %s\n",dump->id,dump->label);
    }
}

/* --rom PATH (DESIGN 3.3): the same dump as the assets is the fast path; another supported dump is extracted. */
static int from_rom(const Options *o,const char *user,const char *base,InstAssets *assets)
{
    InstRom rom;
    if (inst_rom_load(&rom,&inst_game,o->rom)!=INST_ROM_SUPPORTED) {
        message(!o->no_dialog,true,"Can't use this ROM",rom.message);
        inst_rom_free(&rom);
        return EXIT_USER;
    }
    if (assets->status==INST_ASSETS_OK && !assets->predistributed && !strcmp(assets->dump->sha256,rom.sha256)) {
        inst_rom_free(&rom);
        return 0;
    }
    char err[512]="";
    int extracted=inst_assets_extract(&inst_game,user,&rom,NULL,err,sizeof err);
    inst_rom_free(&rom);
    if (extracted) {
        fprintf(stderr,"%s: %s\n",inst_game.game,extracted>0 ? "extraction cancelled" : err);
        return extracted>0 ? EXIT_USER : EXIT_RUNTIME;
    }
    if (inst_assets_check(assets,&inst_game,user,base)!=INST_ASSETS_OK) {
        fprintf(stderr,"%s: the extracted game data does not verify: %s\n",inst_game.game,assets->message);
        return EXIT_RUNTIME;
    }
    return 0;
}

static const char *supported_label(void)
{
    const InstDump *first=NULL;
    size_t count=0;
    for (size_t i=0;i<inst_game.dump_count;i++) {
        if (!inst_game.dumps[i].supported) continue;
        if (!first) first=&inst_game.dumps[i];
        count++;
    }
    if (count>1) return "any supported release";
    return first ? first->label : inst_game.dumps[0].label;
}

/* The game data is missing, damaged or newer: says so and how to cure it. Returns EXIT_USER. */
static int missing_data(bool dialogs,const char *user,const InstAssets *assets)
{
    char title[256],text[2048];
    if (assets->status==INST_ASSETS_NEWER) {
        snprintf(title,sizeof title,"These game files were made by a newer %s",inst_game.product);
        snprintf(text,sizeof text,"The game data in %s/base was made by a newer version of %s. Update %s, or "
                 "start it with --user-dir to use another folder.",user,inst_game.product,inst_game.product);
    } else if (assets->status==INST_ASSETS_OLDER) {
        snprintf(title,sizeof title,"%s needs your ROM again",inst_game.product);
        snprintf(text,sizeof text,"The game data in %s/base was extracted by an older version of %s. Run %s Setup "
                 "and choose your ROM file again to extract it fresh, or start %s with: %s --rom /path/to/rom.z64. "
                 "Your saves and settings are kept.",user,inst_game.product,inst_game.product,inst_game.product,
                 inst_game.game);
    } else if (assets->status==INST_ASSETS_DAMAGED) {
        snprintf(title,sizeof title,"Your extracted game data is damaged");
        snprintf(text,sizeof text,"The game data in %s/base is damaged (%s). Run %s Setup again and choose your "
                 "ROM files, or start %s with: %s --rom /path/to/rom.z64",
                 user,assets->message,inst_game.product,inst_game.product,inst_game.game);
    } else {
        snprintf(title,sizeof title,"%s needs your game cartridge data",inst_game.product);
        snprintf(text,sizeof text,"%s does not include any game data. Run %s Setup and choose your own dump of %s "
                 "(%s), or start %s with: %s --rom /path/to/rom.z64",
                 inst_game.product,inst_game.product,inst_game.title,supported_label(),inst_game.product,
                 inst_game.game);
    }
    message(dialogs,true,title,text);
    return EXIT_USER;
}

enum { PACK_SET_LIMIT = 16 };

typedef struct {
    InstPack *pack;
    char path[INST_PATH];
} PackEntry;

/* The packs the record F/packs/ROMS lists, each opened and verified. count is how many are open, also on failure. */
static int read_pack_set(const char *folder,PackEntry entries[PACK_SET_LIMIT],size_t *count)
{
    const InstDump *ids[PACK_SET_LIMIT];
    size_t listed=0;
    *count=0;
    if (inst_layout_read(&inst_game,folder,ids,PACK_SET_LIMIT,&listed) || !listed) return -1;
    for (size_t i=0;i<listed;i++) {
        PackEntry *entry=&entries[i];
        if (snprintf(entry->path,sizeof entry->path,"%s/packs/%s",folder,ids[i]->id)>=(int)sizeof entry->path ||
            !(entry->pack=inst_layout_open(&inst_game,folder,ids[i]))) return -1;
        (*count)++;
    }
    return 0;
}

/* The prompt marks of a cart's string, kept in the language file with the text they belong to. */
static bool i18n_find_mark(void *context,const char *cart,int language,int string,InstI18nMark *out)
{
    (void)context;
    PromptMark mark;
    if (!prompt_mark_find(prompt_mark_sets,cart,language,string,&mark)) return false;
    out->glyph=mark.glyph;
    out->from=mark.from;
    out->to=mark.to;
    out->word_from=mark.word_from;
    out->word_to=mark.word_to;
    snprintf(out->key_word,sizeof out->key_word,"%s",mark.key_word ? mark.key_word : "");
    return true;
}

/* The installer's locale as the menu's translation: the text of the language, English's where it has none. */
static bool menu_translation(const void *locale,const char *language,int string_id,const char *key,
                             TranslatedString *out)
{
    InstI18nString served;
    if (!(key ? inst_i18n_translate_key(locale,language,key,&served) : inst_i18n_translate(locale,language,string_id,&served)))
        return false;
    out->text=served.text;
    out->has_mark=served.has_mark;
    if (served.has_mark) {
        memset(&out->mark,0,sizeof out->mark);
        out->mark.glyph=served.mark.glyph;
        out->mark.from=served.mark.from;
        out->mark.to=served.mark.to;
        out->mark.word_from=served.mark.word_from;
        out->mark.word_to=served.mark.word_to;
        out->mark.key_word=served.mark.key_word[0] ? served.mark.key_word : NULL;
    }
    return true;
}

/* Adds the menu text of an open pack that the set lacks. A pack whose text does not read leaves the others standing. */
static void i18n_add(InstI18nSet *set,const InstPack *pack)
{
    if (!set || !pack) return;
    size_t added=0;
    if (inst_ragewars_i18n_extract(pack,set,i18n_find_mark,NULL,&added))
        fprintf(stderr,"i18n: the menu text of %s did not read\n",inst_ragewars_pack_dump(pack)->id);
}

/* A mod id the folder name can hold: no path, no dot start. */
static bool mod_id_valid(const char *id)
{
    if (!id[0] || id[0]=='.' || strlen(id)>=64) return false;
    for (const char *p=id;*p;p++)
        if (!((*p>='a' && *p<='z') || (*p>='A' && *p<='Z') || (*p>='0' && *p<='9') || *p=='-' || *p=='_' || *p=='.'))
            return false;
    return true;
}

/* Writes the languages the carts gave, then lays the mod's i18n/ files over them and takes the set into the locale of
 * the running cart. */
static int i18n_finish(InstI18nSet **set,const char *user,const char *assets,const InstPack *base,InstI18nLocale **locale)
{
    char folder[INST_PATH],mod[64];
    if (snprintf(folder,sizeof folder,"%s/i18n",assets)>=(int)sizeof folder) return -1;
    if (inst_i18n_set_write(*set,folder)) fprintf(stderr,"i18n: cannot write %s\n",folder);
    if (Com_ConfigMod(user,mod,sizeof mod) && mod_id_valid(mod)) {
        const char *roots[]={assets,user};
        for (size_t i=0;i<2 && (i==0 || strcmp(roots[0],roots[1]));i++) {
            if (snprintf(folder,sizeof folder,"%s/mods/%s/i18n",roots[i],mod)>=(int)sizeof folder) continue;
            size_t skipped=0;
            if (inst_i18n_set_load(*set,folder,true,&skipped)) return -1;
            if (skipped) fprintf(stderr,"i18n: %zu files of %s are not language files and were left out\n",skipped,folder);
        }
    }
    *locale=inst_ragewars_i18n_locale(base,*set);
    *set=NULL;
    return *locale ? 0 : -1;
}

typedef struct {
    char lock_path[INST_PATH];
    char dir[INST_PATH];
    PackEntry entries[PACK_SET_LIMIT];
    InstRom roms[PACK_SET_LIMIT];
    InstCartSelection old[PACK_SET_LIMIT];
    InstCartSelection added[PACK_SET_LIMIT];
    InstCartSelection target[PACK_SET_LIMIT];
    const InstDump *recorded[PACK_SET_LIMIT];
    const InstDump *wanted[PACK_SET_LIMIT];
    char error[1024];
    InstLayoutResult laid;
} OpenInstallWork;

static int open_installation(Options *o,const char *user,const char *assets,InstPack **pack)
{
    OpenInstallWork *w=calloc(1,sizeof *w);
    if (!w)
        return EXIT_RUNTIME;
    if (snprintf(w->lock_path,sizeof w->lock_path,"%s/packs.lock",user)>=(int)sizeof w->lock_path ||
        snprintf(w->dir,sizeof w->dir,"%s/packs",assets)>=(int)sizeof w->dir-65) {
        free(w);
        return EXIT_RUNTIME;
    }
    PackLock lock=pack_lock_open(w->lock_path);
    if (!pack_lock_ok(lock)) {
        free(w);
        return EXIT_RUNTIME;
    }
    int rc=EXIT_RUNTIME;
    size_t installed=0,rom_count=0,recorded_count=0;
    InstI18nSet *languages=inst_i18n_set_new();
    if (!languages || pack_lock_acquire(lock))
        goto done;
    {
        char i18n_folder[INST_PATH];
        size_t skipped=0;
        if (snprintf(i18n_folder,sizeof i18n_folder,"%s/i18n",assets)>=(int)sizeof i18n_folder ||
            inst_i18n_set_load(languages,i18n_folder,false,&skipped))
            goto done;
        if (skipped) fprintf(stderr,"i18n: %zu files of %s are not language files and were left out\n",skipped,i18n_folder);
    }
    if (inst_layout_read(&inst_game,assets,w->recorded,PACK_SET_LIMIT,&recorded_count)) {
        fprintf(stderr,"installer: the record %s/%s is damaged. Choose the ROMs again to lay the assets anew.\n",
                w->dir,INST_LAYOUT_RECORD);
        if (!o->rom_count) {
            rc=EXIT_USER;
            goto done;
        }
    }
    const InstCartStart start=recorded_count ? INST_CART_START_GAME : INST_CART_START_PICKER;
    if (start==INST_CART_START_GAME && !o->rom_count) {
        if (read_pack_set(assets,w->entries,&installed)) {
            fprintf(stderr,"installer: game pack verification failed in %s\n",w->dir);
            rc=EXIT_USER;
            goto done;
        }
        for (size_t i=0;i<installed;i++) w->old[i]=(InstCartSelection){.dump=inst_ragewars_pack_dump(w->entries[i].pack)};
    }
    for (size_t i=0;i<o->rom_count;i++) {
        InstRom next;
        const InstRomClass kind=inst_rom_load(&next,&inst_game,o->roms[i]);
        if ((kind!=INST_ROM_SUPPORTED && kind!=INST_ROM_UNSUPPORTED) ||
            !inst_ragewars_pack_supported(next.dump)) {
            message(!o->no_dialog,true,"Can't use this ROM",next.message);
            inst_rom_free(&next);
            rc=EXIT_USER;
            goto done;
        }
        size_t k=0;
        while (k<rom_count && w->roms[k].dump!=next.dump) k++;
        if (k<rom_count) inst_rom_free(&next);
        else {
            w->added[rom_count]=(InstCartSelection){.dump=next.dump,.source=o->roms[i]};
            w->roms[rom_count++]=next;
        }
    }
    InstCartPlan plan={.target=w->target};
    const size_t kept=rom_count ? 0 : installed;
    if (inst_game.dump_count>PACK_SET_LIMIT ||
        !inst_cart_plan(&inst_game,w->old,kept,w->added,rom_count,o->remove_carts,o->remove_count,
                        &plan,w->error,sizeof w->error)) {
        fprintf(stderr,"installer: %s\n",inst_game.dump_count>PACK_SET_LIMIT ? "too many catalogue carts" : w->error);
        rc=EXIT_USER;
        goto done;
    }
    o->frag_tag_fix=inst_cart_frag_tag_fix(plan.target,plan.count);
    o->has_german=inst_cart_censored_models(plan.target,plan.count);
    o->cart_count=0;
    for (size_t i=0;i<plan.count;i++) o->carts[o->cart_count++]=plan.target[i].dump;
    (void)Com_ConfigBaseVersion(user,o->base_choice,sizeof o->base_choice);
    const InstDump *const want=inst_cart_base(plan.target,plan.count,o->base_choice);
    if (plan.count && (rom_count || o->remove_count)) {
        for (size_t i=0;i<plan.count;i++) w->wanted[i]=plan.target[i].dump;
        if (inst_layout_apply(&inst_game,assets,w->wanted,plan.count,w->roms,rom_count,NULL,NULL,&w->laid,w->error,sizeof w->error)) {
            fprintf(stderr,"installer: %s\n",w->error);
            goto done;
        }
        for (size_t i=0;i<plan.count;i++) {
            InstPack *checked=inst_layout_open(&inst_game,assets,plan.target[i].dump);
            if (!checked) goto done;
            i18n_add(languages,checked);
            if (plan.target[i].dump==want) {
                inst_pack_close(*pack);
                *pack=checked;
            } else inst_pack_close(checked);
        }
        if (!*pack || i18n_finish(&languages,user,assets,*pack,&o->locale)) goto done;
    } else if (plan.confirm_pack_removal) {
        const InstDump *none[1]={NULL};
        if (inst_layout_apply(&inst_game,assets,none,0,NULL,0,NULL,NULL,&w->laid,w->error,sizeof w->error)) {
            fprintf(stderr,"installer: %s\n",w->error);
            goto done;
        }
        o->extract_only=1;
    } else if (installed) {
        size_t best=0;
        for (size_t i=0;i<installed;i++) i18n_add(languages,w->entries[i].pack);
        while (best<installed && inst_ragewars_pack_dump(w->entries[best].pack)!=want) best++;
        if (best==installed) goto done; /* the plan holds the installed carts, so the base is one of them */
        *pack=w->entries[best].pack;
        w->entries[best].pack=NULL;
        if (i18n_finish(&languages,user,assets,*pack,&o->locale)) goto done;
    } else {
        fprintf(stderr,"installer: select a verified cartridge with --rom PATH\n");
        rc=EXIT_USER;
        goto done;
    }
    if (*pack && !o->extract_only && !o->verify_assets) Mods_Mount(w->dir);
    rc=0;
done:
    inst_i18n_set_free(languages);
    for (size_t i=0;i<rom_count;i++) inst_rom_free(&w->roms[i]);
    for (size_t i=0;i<installed;i++) inst_pack_close(w->entries[i].pack);
    pack_lock_close(lock);
    free(w);
    if (rc==EXIT_RUNTIME)
        fprintf(stderr,"installer: cannot update game packs in %s\n",assets);
    return rc;
}

static bool rom_is_ragewars_pack(const char *path)
{
    InstRom probe;
    const InstRomClass kind=inst_rom_load(&probe,&inst_game,path);
    const bool ok=(kind==INST_ROM_SUPPORTED || kind==INST_ROM_UNSUPPORTED) &&
                  inst_ragewars_pack_supported(probe.dump);
    inst_rom_free(&probe);
    return ok;
}

typedef struct {
    Options o;
    char user[INST_PATH];
    InstAssets assets;
    char program_base[INST_PATH];
    char portable_user[INST_PATH];
    char auto_rom[INST_PATH];
} RunProgramState;

static int program(int argc,char **argv)
{
    RunProgramState *st=calloc(1,sizeof *st);
    if (!st) return EXIT_RUNTIME;
    int rc=EXIT_RUNTIME;
    if (!parse(argc,argv,&st->o)) { rc=EXIT_USAGE; goto out; }
    if (st->o.help) { usage(stdout,argv[0]); rc=0; goto out; }
    if (st->o.version) { version(); rc=0; goto out; }
    const char *base=SDL_GetBasePath();
    if (!base) {
        fprintf(stderr,"%s: cannot find the program folder\n",inst_game.game);
        rc=EXIT_PROGRAM_TREE;
        goto out;
    }
    {
        char error[512];
        /* RECOMPLAUNCHER_DATA keeps priority over a portable.txt marker, as before; only --portable beats it. */
        const char *launcher=getenv("RECOMPLAUNCHER_DATA");
        const bool launcher_wins=!st->o.portable && launcher && launcher[0];
        if (!launcher_wins && inst_portable_requested(base,st->o.portable) && (!st->o.user_dir || !st->o.user_dir[0])) {
            if (inst_portable_user_dir(base,st->portable_user,sizeof st->portable_user)) {
                fprintf(stderr,"%s: portable folder is too long: %s\n",inst_game.game,base);
                rc=EXIT_RUNTIME;
                goto out;
            }
            st->o.user_dir=st->portable_user;
        }
        if (inst_shimmy_user_dir(st->o.user_dir,st->user,sizeof st->user,error,sizeof error)) {
            fprintf(stderr,"%s: no user folder: %s\n",inst_game.game,error);
            rc=EXIT_RUNTIME;
            goto out;
        }
    }
    if (inst_user_prepare(st->user)) {
        fprintf(stderr,"%s: cannot create the user folder %s: %s\n",inst_game.game,st->user,strerror(errno));
        rc=EXIT_RUNTIME;
        goto out;
    }
    const char *rl_data=getenv("RECOMPLAUNCHER_DATA");
    const bool rl_managed=(!st->o.user_dir || !st->o.user_dir[0]) && rl_data && rl_data[0];
    if (rl_managed) {
        char cache_dir[INST_PATH];
        if (snprintf(cache_dir,sizeof cache_dir,"%s/cache",st->user)<(int)sizeof cache_dir) {
            (void)SDL_setenv_unsafe("MESA_SHADER_CACHE_DIR",cache_dir,0);
#if defined(__linux__)
            (void)SDL_setenv_unsafe("XDG_CACHE_HOME",cache_dir,0);
#endif
        }
    }
    InstPack *pack=NULL;
    tee_log(st->user,inst_game.game);
    crash_watch(&st->o);
    const char *assets=st->user;
#ifndef __ANDROID__
    /* Explicit imports retain the CLI user tree. Only an explicit extraction
     * without ROMs upgrades an old profile into the executable's base. Under
     * RECOMPLAUNCHER_DATA, keep all game data strictly inside {data}. */
    if (!st->o.rom_count && !rl_managed && !inst_program_base(st->program_base,sizeof st->program_base,base,false)) {
        if (!inst_layout_recorded(st->program_base) && st->o.extract_only && !st->o.verify_assets &&
            !st->o.remove_count && inst_layout_exists(st->user)) {
            char upgrade_error[1024];
            if (inst_layout_upgrade(&inst_game,st->user,st->program_base,upgrade_error,sizeof upgrade_error)) {
                fprintf(stderr,"installer: %s\n",upgrade_error);
                goto out;
            }
        }
        if (inst_layout_recorded(st->program_base)) assets=st->program_base;
    }
#endif
    const InstDump *laid_ids[PACK_SET_LIMIT];
    size_t laid_count=0;
    const int layout_rc=inst_layout_read(&inst_game,assets,laid_ids,PACK_SET_LIMIT,&laid_count);
    const bool has_gen=(layout_rc!=0 || laid_count>0);
    if (!st->o.rom_count && !has_gen) {
        /* An archive install has no setup to run: a ROM in the program folder is extracted on the first launch, as --rom would. */
        InstAssets probe;
        memset(&probe,0,sizeof probe);
        const bool extracted=inst_assets_check(&probe,&inst_game,st->user,base)!=INST_ASSETS_MISSING;
        if (inst_portable_auto_rom(base,extracted,st->auto_rom,sizeof st->auto_rom)) {
            fprintf(stderr,"%s: first launch, extracting %s\n",inst_game.game,st->auto_rom);
            st->o.rom=st->auto_rom;
            st->o.roms[st->o.rom_count++]=st->auto_rom;
        }
    }
    const bool use_pack_installer=has_gen || st->o.remove_count>0 || st->o.rom_count>1 ||
                                  (st->o.rom_count==1 && rom_is_ragewars_pack(st->o.roms[0]));
    if (use_pack_installer) {
        int install_result=open_installation(&st->o,st->user,assets,&pack);
        if (install_result || st->o.extract_only || st->o.verify_assets) {
            inst_i18n_locale_free(st->o.locale);
            inst_pack_close(pack);
            rc=install_result;
            goto out;
        }
        if (st->o.locale) frontend_translation_set(menu_translation,st->o.locale);
    } else {
        InstAssetsStatus status=inst_assets_check(&st->assets,&inst_game,st->user,base);
        if (st->assets.repaired) fprintf(stderr,"assets: %s\n",st->assets.message);
        if (status==INST_ASSETS_IO) {
            fprintf(stderr,"%s: %s/assets: %s\n",inst_game.game,st->user,st->assets.message);
            rc=EXIT_RUNTIME;
            goto out;
        }
        if (st->o.verify_assets) {
            if (status==INST_ASSETS_OK) {
                fprintf(stderr,"assets: ok %s %s\n",st->assets.dump->id,st->assets.dir);
                rc=0;
                goto out;
            }
            fprintf(stderr,"assets: %s: %s\n",status==INST_ASSETS_MISSING ? "missing" :
                    status==INST_ASSETS_NEWER ? "made by a newer version" :
                    status==INST_ASSETS_OLDER ? "made by an older version" : "Your extracted game data is damaged",
                    st->assets.message);
            rc=EXIT_USER;
            goto out;
        }
        if (st->o.rom && status!=INST_ASSETS_NEWER) {
            int frc=from_rom(&st->o,st->user,base,&st->assets);
            if (frc) { rc=frc; goto out; }
            status=st->assets.status;
        }
        if (status!=INST_ASSETS_OK) {
            rc=missing_data(!st->o.no_dialog,st->user,&st->assets);
            goto out;
        }
        if (st->assets.dump && inst_ragewars_pack_supported(st->assets.dump) &&
            !boot_cart(st->assets.dump)->compiled_base) {
            st->o.roms[0]=st->assets.cart;
            st->o.rom_count=1;
            int install_result=open_installation(&st->o,st->user,assets,&pack);
            if (install_result || st->o.extract_only) {
                inst_i18n_locale_free(st->o.locale);
                inst_pack_close(pack);
                rc=install_result;
                goto out;
            }
            if (st->o.locale) frontend_translation_set(menu_translation,st->o.locale);
        } else {
            if (st->o.extract_only) {
                fprintf(stderr,"assets: ok %s %s\n",st->assets.dump->id,st->assets.dir);
                rc=0;
                goto out;
            }
            Mods_Mount(st->assets.dir);
        }
    }
    /* SIGTERM and SIGINT end the run the way closing the window does, whatever it waits on (sys_wake.h). SDL's own handler
     * would only queue a quit event that the window thread sees after a held gate lets the guest go. */
#ifndef _WIN32
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS,"1");
    if (Sys_WakeInstall()) fprintf(stderr,"%s: no quit signal handler, SIGTERM ends the run without saving\n",inst_game.game);
#endif
    /* A host bound before Sys_GameMain (settings or controls) keeps its binding through the run and after it; only when none
     * is bound does this program bind its flags-only host, for this run, and unbind what it bound. */
    const bool own_host=settings_bind(NULL,boot_settings_load,boot_settings_request,boot_settings_observe);
    const bool own_controls=IN_HostBind(NULL,boot_controls_load,boot_controls_request);
    rc=boot(&st->o,&st->assets,pack,st->user);
    if (st->o.locale) frontend_translation_set(NULL,NULL);
    inst_i18n_locale_free(st->o.locale);
    inst_pack_close(pack);
    if (own_controls) IN_HostUnbind();
    if (own_host) settings_unbind();
    IN_SetEventHook(NULL);
    n64c_boot_frame_set_telemetry(NULL);
    Sys_CrashUninstall();
out:
    free(st);
    return rc;
}

int main(int argc,char **argv)
{
    const int elsewhere=n64c_host_process_start(argc,argv);
    if (elsewhere>=0) return elsewhere;
    /* The guest thread stacks are held before SDL, OpenGL, Vulkan or an audio driver loads and allocates: a driver that
     * takes 0x60000000 later no longer meets a free range there. A band with no room is named once the log is open. */
    (void)n64c_host_guest_stack_reserve(N64C_GUEST_STACK_SLOT);
    Dbg_Boot();
    inst_world_set_fact(world_fact_check,NULL);
    return n64c_host_run(program,argc,argv);
}
