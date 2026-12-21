/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio_game_players.h"
#include "mixer_tree.h"
#include "audio_release_assets.h"
#include "../core/n64c_host_fpu.h"
#include "COMMON/ALBANK_S.H"
#include "COMMON/SOUNDVOICEPOOL.H"
#include "mods.h"
extern const AudioPlaybackContextView g_soundElementContext;
#include "PORT/GUEST_ADDRESS.H"
#include "assets/asset_handle.h"
#if __SIZEOF_POINTER__ > 4
extern void *guest_pointer(unsigned int word);
#endif
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct MusicPlayer {
    struct MusicPlayer *next;
    void *guest;
    void *sequence_data;
    AudioMusic music;
    float *replacement;
    size_t replacement_frames, position;
    bool reported; /* its sequence failed and the log says so */
    const void *view_data; /* the pack bytes the game named, read again when the first read did not open */
    size_t view_size;
    bool retry;
    bool waiting;       /* the pager has not mapped all the pages of its sequence yet */
    bool start_pending; /* the game asked it to play while it waited: it starts when the pages are in */
} MusicPlayer;

typedef struct {
    const ALSound_s *token;       /* the guest's own name for the sound */
    const MixerSound *sound;      /* NULL for a streamed sound, which no bank holds */
    bool streamed;                /* the guest allocated it with rw_audio_snd_alloc_streamed: the decoder feeds it */
    AudioVoice voice;
    float pitch, gain;
    uint8_t pan, send, priority;
} SoundSlot;

typedef struct SoundPlayer {
    struct SoundPlayer *next;
    void *guest;
    unsigned count;
    int selected;
    SoundSlot slots[];
} SoundPlayer;

static AudioPlayerClock clock_state;
static MusicPlayer *music_players;
static SoundPlayer *sound_players;
static const MixerTree *tree;
static uintptr_t control;
static size_t extent;
static uint32_t *font_sounds; /* record offsets of the queried bank's first instrument, ascending, 0 for a missing link */
static uint32_t font_count, font_offset;
static bool font_loaded;
/* A request the players cannot honour: that one player or sound is left out, the rest go on. */
static void drop(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void drop(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    fprintf(stderr, "release-audio: ");
    vfprintf(stderr, fmt, args);
    fputc('\n', stderr);
    va_end(args);
}

/* The game exposes one decoder. Keep both sides of an interpolation
 * boundary and let the serialized audio worker request blocks. */
enum { DIALOGUE_BLOCK = 256, DIALOGUE_MAX_BLOCKS = 16384 };
static SoundSlot *dialogue_owner;
static MixerWave dialogue_wave;
static int16_t dialogue_pcm[2][DIALOGUE_BLOCK];
static unsigned dialogue_decoded;
static bool dialogue_fault;
static unsigned dialogue_fault_block;

extern void SoundElement_UpdateContext(void);
extern unsigned Audio_GetDecodeFramesRemaining(void);
extern void *Audio_NextDecodedSampleBlock(void);

static const void *guest_word_ptr(uint32_t word)
{
#if __SIZEOF_POINTER__ > 4
    return guest_pointer(word);
#else
    return (const void *)(uintptr_t)word;
#endif
}

/* A guest pointer into the mapped container names a record by its byte offset. The records themselves are the native
 * descriptors the bank decoded from the ROM; nothing here dereferences guest memory. */
static bool control_offset(const void *ptr, uint32_t *offset)
{
    uintptr_t address = (uintptr_t)ptr;
#if __SIZEOF_POINTER__ > 4
    if (address >> 32 == UINT32_MAX) address = (uintptr_t)guest_pointer((uint32_t)address);
#endif
    if (!tree || address < control || address - control >= extent) return false;
    *offset = (uint32_t)(address - control);
    return true;
}

static const MixerSound *control_sound(const void *ptr)
{
    uint32_t offset;
    return control_offset(ptr, &offset) ? mixer_tree_sound(tree, offset) : NULL;
}

static bool read_patch(const MixerSound *sound, AudioPatch *patch)
{
    const MixerEnvelope *env = sound ? sound->envelope : NULL;
    if (!env) return false;
    *patch = (AudioPatch){
        .wave = sound->wave,
        .attack = env->attack, .decay = env->decay, .release = env->release,
        .attack_gain = env->attackVolume / 127.0f, .decay_gain = env->decayVolume / 127.0f,
        .gain = sound->volume / 127.0f, .pitch = 1,
        .pan = sound->pan
    };
    return patch->wave != NULL;
}

static bool select_patch(const void *data, unsigned program, unsigned channel,
                         unsigned key, unsigned velocity, AudioPatch *patch)
{
    uint32_t offset;
    const MixerProgramBank *bank = control_offset(data, &offset) ? mixer_tree_program(tree, offset) : NULL;
    if (!bank) return false;
    const MixerInstrument *instrument = bank->percussion;
    if (channel != 9 || !instrument) {
        if (program >= bank->instrumentCount) return false;
        instrument = bank->instruments[program];
    }
    if (!instrument || instrument->soundCount == 0) return false;

    for (uint32_t i = 0; i < instrument->soundCount; i++) {
        const MixerSound *sound = instrument->sounds[i];
        const MixerKeyMap *map = sound ? sound->keyMap : NULL;
        if (!map) continue;
        if (key < map->keyMin || key > map->keyMax ||
            velocity < map->velocityMin || velocity > map->velocityMax) continue;
        if (!read_patch(sound, patch)) return false;
        int cents = ((int)key - map->keyBase) * 100 + map->detune;
        patch->pitch = exp2f(cents / 1200.0f);
        /* Compact sequences express pitch as a source step at the synth rate. */
        patch->priority = instrument->priority;
        patch->gain *= instrument->volume / 127.0f;
        int pan = patch->pan + instrument->pan - 64;
        patch->pan = pan < 0 ? 0 : pan > 127 ? 127 : pan;
        patch->bend_cents = instrument->bendRange > 0 ? instrument->bendRange : 200;
        return true;
    }
    return false;
}

void audio_game_players_init(MixerSynth *synth, MixerHandles *handles, unsigned rate)
{
    clock_state = (AudioPlayerClock){.synth = synth, .handles = handles, .rate = rate};
}

static int by_offset(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

bool audio_game_players_control(const MixerBank *bank, const void *base, size_t size)
{
    /* base is only the address the game mapped the container at: the tables come from the ROM decode. */
    tree = mixer_bank_tree(bank);
    if (!tree) return false;
    control = (uintptr_t)base;
    extent = size;
    free(font_sounds);
    font_sounds = NULL;
    font_count = 0;
    font_offset = 0;
    font_loaded = false;
    return true;
}

/* Answers of the native bank to the game's sound context, music bank select and note start: guest words, as the game's
 * own reads of the mapped container gave them, with 0 where the container holds none. Bounded by the decoded tree. */
static uint32_t control_word_of(uint32_t offset)
{
    if (!control || !tree) return 0;
    const void *record = (const void *)(control + offset);
#if __SIZEOF_POINTER__ > 4
    return n64c_guest_word(record);
#else
    return (uint32_t)(uintptr_t)record;
#endif
}

uint32_t rw_audio_control_word(uint32_t n)
{
    return tree ? mixer_tree_head(tree, n) : 0;
}

uint32_t rw_audio_control_file_bank(uint32_t file)
{
    uint32_t offset;
    if (!tree || !file || !control_offset(guest_word_ptr(file), &offset)) return 0;
    for (size_t f = 0; f < mixer_tree_file_count(tree); f++) {
        if (mixer_tree_file_offset(tree, f) != offset) continue;
        const MixerProgramBank *program = mixer_tree_file_program(tree, f, 0);
        return program ? control_word_of(program->id) : 0;
    }
    return 0;
}

uint32_t rw_audio_control_font(void)
{
    if (!tree) return 0;
    uint32_t file = rw_audio_control_word(3);
    if (file) return rw_audio_control_file_bank(file);
    const MixerProgramBank *program = mixer_tree_file_program(tree, 0, 0);
    return program ? control_word_of(program->id) : 0;
}

#if __SIZEOF_POINTER__ > 4
/* One read of the byte at a guest address inside the mapped container: the page request the 32 bit build's own read takes. */
static void touch_word(uint32_t word)
{
    uint32_t offset;
    const volatile uint8_t *byte = guest_word_ptr(word);
    if (byte && control_offset((const void *)byte, &offset)) (void)*byte;
}
#endif

/* The page requests the 32 bit guest makes by reading the container in Sound_InitializeContext (SOUND.c): the head words
 * and the bank array of the file (step 0), then the first bank's instrument array and the sound count of its first
 * instrument (step 1). The 64 bit build takes its values from the native tree and reads none of them, but the pager is
 * guest state, and the request it takes moves the game thread and the event pool, so the same pages are asked for here at
 * the same addresses and in the same order. The value read is dropped. */
void rw_audio_touch_container(unsigned step)
{
#if __SIZEOF_POINTER__ > 4
    if (!tree) return;
    if (step == 0) {
        touch_word(control_word_of(4));
        uint32_t file = rw_audio_control_word(3);
        if (file) touch_word(file + 4); /* ALBankFile.bankArray[0] */
        return;
    }
    uint32_t font = rw_audio_control_font(), offset;
    const MixerProgramBank *program = font && control_offset(guest_word_ptr(font), &offset) ? mixer_tree_program(tree, offset) : NULL;
    if (!program) return;
    touch_word(font + 12); /* ALBank.instArray[0] */
    const MixerInstrument *instrument = program->instrumentCount ? program->instruments[0] : NULL;
    if (instrument) touch_word(control_word_of(instrument->id) + 14); /* ALInstrument.soundCount */
#else
    (void)step;
#endif
}

static bool select_sound_bank(uint32_t bank)
{
    uint32_t offset;
    if (!tree || !bank || !control_offset(guest_word_ptr(bank), &offset)) return false;
    if (font_loaded && font_offset == offset) return true;
    const MixerProgramBank *program = mixer_tree_program(tree, offset);
    if (!program) return false;
    free(font_sounds);
    font_sounds = NULL;
    font_count = 0;
    font_offset = offset;
    font_loaded = true;
    const MixerInstrument *instrument = program->instrumentCount ? program->instruments[0] : NULL;
    if (!instrument || !instrument->soundCount) return true;
    font_sounds = malloc(instrument->soundCount * sizeof *font_sounds);
    if (!font_sounds) { drop("out of memory for the sound table of a bank"); font_loaded = false; return false; }
    for (uint32_t i = 0; i < instrument->soundCount; i++)
        font_sounds[i] = instrument->sounds[i] ? instrument->sounds[i]->id : 0;
    qsort(font_sounds, instrument->soundCount, sizeof *font_sounds, by_offset);
    font_count = instrument->soundCount;
    return true;
}

int32_t rw_audio_control_sound_count(uint32_t bank)
{
    return select_sound_bank(bank) ? (int32_t)font_count : 0;
}

uint32_t rw_audio_control_sound(uint32_t bank, int32_t index)
{
    if (!select_sound_bank(bank) || index < 0 || (uint32_t)index >= font_count) return 0;
    return font_sounds[index] ? control_word_of(font_sounds[index]) : 0;
}

/* The game names a sequence player by the word it stored, which on native 64 bit is a handle word of the audio heap: the
 * player is the native object that word resolves to, and a stale word resolves to none. A pointer is its own name. */
static void *player_key(void *guest)
{
#if __SIZEOF_POINTER__ > 4
    const uintptr_t word = (uintptr_t)guest;
    if (word <= UINT32_MAX && n64c_asset_handle_is_word((uint32_t)word)) return guest_pointer((unsigned int)word);
#endif
    return guest;
}

static MusicPlayer *find_music(const void *guest)
{
    const void *key = player_key((void *)guest);
    if (!key) return NULL;
    for (MusicPlayer *p = music_players; p; p = p->next)
        if (p->guest == key) return p;
    return NULL;
}

static SoundPlayer *find_sound(const void *guest)
{
    for (SoundPlayer *p = sound_players; p; p = p->next)
        if (p->guest == guest) return p;
    return NULL;
}

static SoundSlot *sound_slot(SoundPlayer *p, int id)
{
    return p && id >= 0 && (unsigned)id < p->count && p->slots[id].token ? &p->slots[id] : NULL;
}

static SoundSlot *selected(void *guest)
{
    SoundPlayer *p = find_sound(guest);
    return p ? sound_slot(p, p->selected) : NULL;
}

void rw_audio_csp_new(void *guest, const void *config)
{
    if (!clock_state.synth) return;
    (void)config;
    guest = player_key(guest);
    if (!guest) return;
    MusicPlayer *p = find_music(guest);
    if (!p) {
        p = calloc(1, sizeof *p);
        if (!p) { drop("out of memory for a sequence player"); return; }
        p->guest = guest;
        p->next = music_players;
        music_players = p;
    }
    p->music.select = select_patch;
}

/* The caller's original sequence allocation holds a bounded view on this path. */
typedef struct {
    const void *data;
    size_t size;
    unsigned id;
} SequenceView;

void rw_audio_cseq_new(void *sequence, const void *data, const uint32_t *pack, int count)
{
    SequenceView view = {0};
    view.id = UINT32_MAX;
    /* Sound_LoadSoundAndSequenceTables installs these together in the game's audio context. */
    const AudioPlaybackContextView *context = &g_soundElementContext;
    const s32 *ids = (uintptr_t)pack == (u32)context->songs && count == context->resourceIndexCount
                    ? (const s32 *)(uintptr_t)(u32)context->resourceIndexTable : NULL;
    uintptr_t base = (uintptr_t)pack, address = (uintptr_t)data;
    AudioReleaseSequenceTable table;
    if (pack && address >= base && address - base <= UINT32_MAX &&
        audio_release_sequence_table_decode(&table, pack, 2 + 2 * (size_t)(count > 0 ? count : 0), count)) {
        const AudioReleaseSequenceSpan *span = audio_release_sequence_table_find(&table, (uint32_t)(address - base));
        if (span) {
            view = (SequenceView){data, span->end - span->start, ids ? (unsigned)ids[span - table.span] : UINT32_MAX};
        }
    }
    memcpy(sequence, &view, sizeof view);
}

extern int native_task_pages_ready(const void *start, size_t bytes);

/* Are the pager mapped pages of the player's sequence all in? The audio worker is a native task step with no thread a TLB
 * miss could stop, so a page that is not mapped is asked of the pager here, as the miss would have asked, once, and the
 * copy waits for a later step. Outside a step the copy reads the pages and takes the misses itself. */
static bool sequence_resident(MusicPlayer *p)
{
    return native_task_pages_ready(p->view_data, p->view_size) != 0;
}

/* Copies the sequence the player was given and opens it. The copy is the player's own, so the pack can move on. False
 * with waiting set means its pages are not all mapped yet. */
static bool open_sequence(MusicPlayer *p)
{
    p->waiting = !sequence_resident(p);
    if (p->waiting) return false;
    void *copy = p->view_size ? malloc(p->view_size) : NULL;
    if (copy) memcpy(copy, p->view_data, p->view_size);
    free(p->sequence_data);
    p->sequence_data = copy;
    return audio_music_open(&p->music, copy, copy ? p->view_size : 0, true);
}

void rw_audio_csp_set_seq(void *guest, const void *sequence)
{
    MusicPlayer *p = find_music(guest);
    /* The sequence is a record the game allocated too, so on native 64 bit it is named by a handle word as well. */
    sequence = player_key((void *)sequence);
    if (!p || !sequence) return;
    SequenceView view;
    memcpy(&view, sequence, sizeof view);
    for (unsigned i = 0; i < AUDIO_MUSIC_NOTES; i++)
        audio_voice_clear(&clock_state, &p->music.notes[i].voice);
    p->music.playing = false;
    p->start_pending = false;
    p->view_data = view.data;
    p->view_size = view.size;
    /* The game sets a sequence as its pager is still filling the pack's pages, so the bytes read now can be the
     * pager's blank fill. A sequence that does not open now is read again when it plays, and reported only then. */
    p->retry = !open_sequence(p);
    p->reported = p->retry && !p->waiting;
    Mods_FreeMusic(p->replacement);
    p->replacement = NULL;
    p->replacement_frames = p->position = 0;
    if (view.id != UINT32_MAX) {
        N64C_HOST_FPU_SCOPE();
        p->replacement = Mods_LoadMusic(view.id, clock_state.rate, &p->replacement_frames);
    }
    p->music.muted = p->replacement != NULL;
}

void rw_audio_csp_set_bank(void *guest, const void *bank)
{
    MusicPlayer *p = find_music(guest);
    if (p) p->music.bank = bank;
}

void rw_audio_csp_play(void *guest)
{
    MusicPlayer *p = find_music(guest);
    if (p && p->waiting) {
        p->start_pending = true; /* it starts from the top of the sequence once its pages are in */
        return;
    }
    if (p && p->retry && !p->music.playing) {
        p->retry = false;
        if (open_sequence(p)) {
            p->reported = false;
        } else if (p->waiting) {
            p->retry = true;
            p->start_pending = true;
            return;
        } else {
            uint32_t word[3] = {0};
            if (p->sequence_data && p->view_size >= sizeof word) memcpy(word, p->sequence_data, sizeof word);
            drop("invalid compact sequence (%zu bytes, header words %08x %08x %08x): the player stays silent",
                 p->view_size, word[0], word[1], word[2]);
        }
    }
    if (p && !p->music.playing) p->position = 0;
    if (p) audio_music_start(&clock_state, &p->music);
}

void rw_audio_csp_stop(void *guest)
{
    MusicPlayer *p = find_music(guest);
    if (!p) return;
    p->start_pending = false;
    N64C_HOST_FPU_SCOPE();
    audio_music_stop(&clock_state, &p->music);
}

int rw_audio_csp_state(void *guest)
{
    MusicPlayer *p = find_music(guest);
    return p && (p->music.playing || p->start_pending);
}

void rw_audio_csp_set_vol(void *guest, int16_t volume)
{
    MusicPlayer *p = find_music(guest);
    if (!p) return;
    N64C_HOST_FPU_SCOPE();
    p->music.volume = volume > 0 ? volume / 32767.0f : 0;
    audio_music_controls(&clock_state, &p->music);
}

void rw_audio_csp_set_fx(void *guest, unsigned channel, uint8_t send)
{
    MusicPlayer *p = find_music(guest);
    if (!p || channel >= 16) return;
    N64C_HOST_FPU_SCOPE();
    p->music.channels[channel].send = send;
    audio_music_controls(&clock_state, &p->music);
}

static void clear_slot(SoundSlot *slot)
{
    audio_voice_clear(&clock_state, &slot->voice);
    if (dialogue_owner == slot) {
        mixer_synth_forget_wave(clock_state.synth, &dialogue_wave);
        dialogue_owner = NULL;
    }
    *slot = (SoundSlot){0};
}

void rw_audio_snd_new(void *guest, const int32_t *config)
{
    if (!clock_state.synth) return;
    SoundPlayer **link = &sound_players;
    while (*link && (*link)->guest != guest) link = &(*link)->next;
    if (*link) {
        SoundPlayer *old = *link;
        for (unsigned i = 0; i < old->count; i++) clear_slot(&old->slots[i]);
        *link = old->next;
        free(old);
    }
    if (config[0] <= 0 || config[0] > INT16_MAX) { drop("a sound player of %d sounds is not made", (int)config[0]); return; }
    SoundPlayer *p = calloc(1, sizeof *p + config[0] * sizeof *p->slots);
    if (!p) { drop("out of memory for a sound player of %d sounds", (int)config[0]); return; }
    p->guest = guest;
    p->count = config[0];
    p->selected = -1;
    p->next = sound_players;
    sound_players = p;
}

int16_t rw_audio_snd_alloc(void *guest, const ALSound_s *sound)
{
    SoundPlayer *p = find_sound(guest);
    if (!p || !sound) return -1;
    for (unsigned i = 0; i < p->count; i++) {
        if (p->slots[i].token) continue;
        const MixerSound *record = control_sound(sound);
        p->slots[i] = (SoundSlot){.token = sound, .sound = record, .pitch = 1, .gain = 1,
                                  .pan = record ? record->pan : 64,
                                  .priority = 64};
        return i;
    }
    return -1;
}

/* A sound the decoder feeds (the game's one decoded dialogue stream) instead of a bank holding its samples: the game
 * names it when it allocates the slot. */
int16_t rw_audio_snd_alloc_streamed(void *guest, const ALSound_s *sound)
{
    const int16_t id = rw_audio_snd_alloc(guest, sound);
    SoundSlot *slot = sound_slot(find_sound(guest), id);
    if (slot) {
        slot->sound = NULL;
        slot->streamed = true;
    }
    return id;
}

void rw_audio_snd_dealloc(void *guest, int16_t id)
{
    SoundSlot *slot = sound_slot(find_sound(guest), id);
    if (slot) clear_slot(slot);
}

void rw_audio_snd_select(void *guest, int16_t id)
{
    SoundPlayer *p = find_sound(guest);
    if (p) p->selected = id;
}

int rw_audio_snd_state(void *guest)
{
    SoundSlot *slot = selected(guest);
    return slot && audio_voice_playing(&clock_state, &slot->voice);
}

void rw_audio_snd_stop(void *guest)
{
    SoundSlot *slot = selected(guest);
    if (!slot) return;
    N64C_HOST_FPU_SCOPE();
    audio_voice_release(&clock_state, &slot->voice);
}

/* The voice reads the stream forward, never faster than one block per output frame (the pitch is held to DIALOGUE_BLOCK),
 * so it asks for the block being decoded or one of the two held. Anything else is a state that must not happen. */
static int16_t dialogue_sample(uint32_t index)
{
    unsigned block = index / DIALOGUE_BLOCK;
    if (block > dialogue_decoded || (block < dialogue_decoded && dialogue_decoded - block > 2)) {
        dialogue_fault = true; /* the voice is dropped after this frame: the mixer is mid render here */
        dialogue_fault_block = block;
        return 0;
    }
    if (block >= dialogue_decoded) {
        const void *pcm = Audio_NextDecodedSampleBlock();
        if (pcm) {
            memcpy(dialogue_pcm[block % 2], pcm, sizeof dialogue_pcm[0]);
        } else {
            memset(dialogue_pcm[block % 2], 0, sizeof dialogue_pcm[0]);
        }
        dialogue_decoded++;
    }
    return dialogue_pcm[block % 2][index % DIALOGUE_BLOCK];
}

static bool prepare_dialogue(SoundSlot *slot, AudioPatch *patch)
{
    unsigned blocks = Audio_GetDecodeFramesRemaining();
    if (!blocks || blocks > DIALOGUE_MAX_BLOCKS) return false;
    if (dialogue_owner) audio_voice_clear(&clock_state, &dialogue_owner->voice);
    mixer_synth_forget_wave(clock_state.synth, &dialogue_wave);
    dialogue_owner = slot;
    dialogue_decoded = 0;
    dialogue_wave = (MixerWave){.count = blocks * DIALOGUE_BLOCK,
                                .read_sample = dialogue_sample};
    *patch = (AudioPatch){.wave = &dialogue_wave, .attack_gain = 1,
                          .decay = -1, .gain = 1, .pitch = 1};
    return true;
}

void rw_audio_snd_play(void *guest)
{
    SoundSlot *slot = selected(guest);
    if (!slot) return;
    AudioPatch patch;
    const bool dialogue = slot->streamed;
    if (dialogue) {
        if (slot->pitch > DIALOGUE_BLOCK || !prepare_dialogue(slot, &patch)) return;
    } else if (audio_voice_playing(&clock_state, &slot->voice)) {
        return;
    }
    N64C_HOST_FPU_SCOPE();
    if (dialogue || read_patch(slot->sound, &patch))
        audio_voice_start(&clock_state, &slot->voice, patch, slot->gain,
                          slot->pitch, slot->pan, slot->send, slot->priority);
}

static void update_slot(SoundSlot *slot)
{
    slot->voice.gain = slot->gain;
    slot->voice.pitch = slot->pitch;
    slot->voice.pan = slot->pan;
    slot->voice.send = slot->send;
    audio_voice_update(&clock_state, &slot->voice);
}

void rw_audio_snd_pitch(void *guest, float pitch)
{
    SoundSlot *slot = selected(guest);
    if (!slot) return;
    N64C_HOST_FPU_SCOPE();
    if (isfinite(pitch) && pitch > 0 &&
        (!slot->streamed || pitch <= DIALOGUE_BLOCK)) {
        slot->pitch = pitch;
        update_slot(slot);
    }
}

void rw_audio_snd_vol(void *guest, int16_t volume)
{
    SoundSlot *slot = selected(guest);
    if (!slot) return;
    N64C_HOST_FPU_SCOPE();
    slot->gain = volume > 0 ? volume / 32767.0f : 0;
    update_slot(slot);
}

void rw_audio_snd_pan(void *guest, uint8_t pan)
{
    SoundSlot *slot = selected(guest);
    if (!slot) return;
    N64C_HOST_FPU_SCOPE();
    slot->pan = pan > 127 ? 127 : pan;
    update_slot(slot);
}

void rw_audio_snd_fx(void *guest, uint8_t send)
{
    SoundSlot *slot = selected(guest);
    if (!slot) return;
    N64C_HOST_FPU_SCOPE();
    slot->send = send;
    update_slot(slot);
}

void rw_audio_snd_priority(void *guest, int16_t id, uint8_t priority)
{
    SoundSlot *slot = sound_slot(find_sound(guest), id);
    if (!slot) return;
    slot->priority = priority;
    mixer_handles_set_priority(clock_state.handles, slot->voice.key, priority);
}

void audio_game_players_render(float *pcm, size_t frames)
{
    for (size_t i = 0; i < frames; i++) {
        for (MusicPlayer *p = music_players; p; p = p->next) {
            audio_music_service(&clock_state, &p->music);
            if (p->music.failed && !p->reported) {
                drop("the sequence player stopped on an invalid event: it stays silent");
                p->reported = true;
            }
        }
        for (SoundPlayer *p = sound_players; p; p = p->next)
            for (unsigned j = 0; j < p->count; j++)
                audio_voice_service(&clock_state, &p->slots[j].voice);
        mixer_synth_render(clock_state.synth, pcm + 2 * i, 1);
        if (dialogue_fault) {
            drop("dialogue voice dropped: it read block %u with %u decoded", dialogue_fault_block, dialogue_decoded);
            dialogue_fault = false;
            if (dialogue_owner) {
                audio_voice_clear(&clock_state, &dialogue_owner->voice);
                dialogue_owner = NULL;
            }
            mixer_synth_forget_wave(clock_state.synth, &dialogue_wave);
        }
        float left = 0.f, right = 0.f;
        bool replacement_playing = false;
        for (MusicPlayer *p = music_players; p; p = p->next) {
            if (!p->replacement || !p->music.playing) continue;
            left += p->replacement[2 * p->position] * p->music.volume;
            right += p->replacement[2 * p->position + 1] * p->music.volume;
            if (++p->position == p->replacement_frames) p->position = 0;
            replacement_playing = true;
        }
        if (replacement_playing) {
            pcm[2 * i] = fmaxf(-1.f, fminf(1.f, pcm[2 * i] + left));
            pcm[2 * i + 1] = fmaxf(-1.f, fminf(1.f, pcm[2 * i + 1] + right));
        }
        clock_state.now++;
    }
}

/* A sequence that waited for the pager opens once its pages are mapped, and starts if the game asked it to play. */
static void resume_music(void)
{
    for (MusicPlayer *p = music_players; p; p = p->next) {
        if (!p->waiting) continue;
        const bool opened = open_sequence(p);
        if (p->waiting) continue;
        p->retry = false;
        if (!opened) {
            p->start_pending = false;
            drop("invalid compact sequence (%zu bytes): the player stays silent", p->view_size);
            continue;
        }
        p->reported = false;
        if (p->start_pending) {
            p->start_pending = false;
            p->position = 0;
            audio_music_start(&clock_state, &p->music);
        }
    }
}

extern void SoundElement_ResumeMusic(void);
extern int native_task_take_page_wait(void);
extern int g_audioPumpDeferred;

/* The game's audio update is waiting for a page: a thread would be stopped in it, so no tick is taken meanwhile. */
bool audio_game_players_blocked(void)
{
    return g_audioPumpDeferred != 0;
}

void audio_game_players_step(float *pcm, size_t frames)
{
    {
        N64C_HOST_FPU_SCOPE();
        if (frames == AUDIO_PLAYERS_RESUME) {
            /* The pager mapped a page this worker asked for: what waited for it goes on, and no audio tick is taken. */
            resume_music();
            if (native_task_take_page_wait()) return; /* a sequence asked for its next page */
            SoundElement_ResumeMusic();
            return;
        }
        audio_game_players_render(pcm, frames);
    }

    /* The game pumps requests and fades once per audio tick, after mixing. */
    SoundElement_UpdateContext();
}

void audio_game_players_close(void)
{
    while (sound_players) {
        SoundPlayer *p = sound_players;
        sound_players = p->next;
        for (unsigned i = 0; i < p->count; i++) clear_slot(&p->slots[i]);
        free(p);
    }
    while (music_players) {
        MusicPlayer *p = music_players;
        music_players = p->next;
        for (unsigned i = 0; i < AUDIO_MUSIC_NOTES; i++)
            audio_voice_clear(&clock_state, &p->music.notes[i].voice);
        Mods_FreeMusic(p->replacement);
        free(p->sequence_data);
        free(p);
    }
    clock_state = (AudioPlayerClock){0};
    tree = NULL;
    control = extent = 0;
    free(font_sounds);
    font_sounds = NULL;
    font_count = font_offset = 0;
    font_loaded = false;
    dialogue_fault = false;
}
