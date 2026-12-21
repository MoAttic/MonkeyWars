/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../mixer/audio_game_players.h"
#include "COMMON/ALBANK_S.H"
#include "COMMON/SOUNDVOICEPOOL.H"
#include "mods.h"

#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

const AudioPlaybackContextView g_soundElementContext;
float *Mods_LoadMusic(unsigned id, unsigned rate, size_t *frames)
{
    (void)id;
    (void)rate;
    (void)frames;
    return NULL;
}
void Mods_FreeMusic(float *samples) { (void)samples; }

extern void rw_audio_csp_new(void *, const void *);
extern void rw_audio_cseq_new(void *, const void *, const uint32_t *, int);
extern void rw_audio_csp_set_seq(void *, const void *);
extern void rw_audio_csp_set_bank(void *, const void *);
extern void rw_audio_csp_play(void *);
extern int rw_audio_csp_state(void *);
extern void rw_audio_snd_new(void *, const int32_t *);
extern int16_t rw_audio_snd_alloc(void *, const ALSound_s *);
extern int16_t rw_audio_snd_alloc_streamed(void *, const ALSound_s *);
extern void rw_audio_snd_dealloc(void *, int16_t);
extern void rw_audio_snd_select(void *, int16_t);
extern void rw_audio_snd_play(void *);
extern void rw_audio_snd_stop(void *);
extern int rw_audio_snd_state(void *);
extern void rw_audio_snd_priority(void *, int16_t, uint8_t);
extern void rw_audio_snd_pitch(void *, float);
extern void rw_audio_snd_vol(void *, int16_t);
extern void rw_audio_snd_pan(void *, uint8_t);

static char dialogue_sample_record[4]; /* the game's decoded dialogue sample: only its address is the sound's name */
static unsigned blocks;
static int16_t dialogue_level = 16000;
unsigned Audio_GetDecodeFramesRemaining(void) { return blocks; }
void *Audio_NextDecodedSampleBlock(void)
{
    static int16_t block[256];
    block[0] = block[1] = block[2] = dialogue_level;
    if (!blocks) return NULL;
    blocks--;
    return block;
}

/* The game's mapping of the container. The players read none of it: its addresses only name records by offset. */
enum { FILE_ = 0x14, BANK = 0x20, INST = 0x30, SOUND = 0x50, ENVELOPE = 0x60, KEY = 0x70, WAVE = 0x80 };
typedef struct {
    uint8_t bytes[0x100];
} GuestBank;

#if __SIZEOF_POINTER__ > 4
static uintptr_t guest_base;
static size_t guest_size;
static void *handle_target; /* what the handle word 0xCA010001 resolves to, as the process handle table would */
static void *sequence_target; /* what the handle word 0xCA010002 resolves to */
unsigned int n64c_guest_word(const void *host)
{
    uintptr_t a = (uintptr_t)host;
    if (host && guest_base && a >= guest_base && a < guest_base + guest_size)
        return (unsigned int)(0x80000000u + (a - guest_base));
    return 0;
}
static unsigned int touched[32];
static unsigned touched_count;
void *guest_pointer(unsigned int word)
{
    if (touched_count < 32) touched[touched_count++] = word;
    if (word == 0xCA010001u) return handle_target;
    if (word == 0xCA010002u) return sequence_target;
    if (guest_base && word >= 0x80000000u && (size_t)(word - 0x80000000u) < guest_size)
        return (void *)(guest_base + (size_t)(word - 0x80000000u));
    return NULL;
}
#endif

static void be32(uint8_t *data, unsigned offset, uint32_t value)
{
    for (unsigned i = 0; i < 4; i++) data[offset + i] = value >> (24 - 8 * i);
}

static MixerBank *make_bank_with_file_head(uint32_t head3)
{
    uint8_t ctl[0x100] = {0};
    be32(ctl, 0, 1);
    be32(ctl, 4, FILE_);
    be32(ctl, 12, head3);
    ctl[FILE_ + 3] = 1;
    ctl[BANK + 1] = 1;
    be32(ctl, BANK + 4, 2000);
    ctl[INST] = 127; ctl[INST + 1] = 64; ctl[INST + 2] = 64;
    ctl[INST + 15] = 1;
    be32(ctl, FILE_ + 4, BANK);
    be32(ctl, BANK + 12, INST);
    be32(ctl, INST + 16, SOUND);
    be32(ctl, SOUND, ENVELOPE);
    be32(ctl, SOUND + 4, KEY);
    be32(ctl, SOUND + 8, WAVE);
    ctl[SOUND + 12] = 64; ctl[SOUND + 13] = 127;
    be32(ctl, ENVELOPE + 4, (uint32_t)-1); /* decay */
    be32(ctl, ENVELOPE + 8, 2000);         /* release */
    ctl[ENVELOPE + 12] = 127;
    ctl[KEY + 1] = 127; ctl[KEY + 2] = 60; ctl[KEY + 3] = 60; ctl[KEY + 4] = 60;
    be32(ctl, WAVE + 4, 8);
    ctl[WAVE + 8] = 1; /* raw PCM */
    const uint8_t tbl[] = {0x40, 0, 0x40, 0, 0x40, 0, 0x40, 0};
    return mixer_bank_load(ctl, sizeof ctl, tbl, sizeof tbl);
}

static MixerBank *make_bank(void)
{
    return make_bank_with_file_head(0);
}

#if __SIZEOF_POINTER__ > 4
/* The guest words asked for, among the lookups the touch makes on the way, hold `want` in this order. */
static int in_order(const unsigned int *want, unsigned n)
{
    unsigned next = 0;
    for (unsigned i = 0; i < touched_count && next < n; i++)
        if (touched[i] == want[next]) next++;
    return next == n;
}

/* The 32 bit guest reads the container in Sound_InitializeContext and the pager takes a page request for each page it has
 * not mapped. The 64 bit build reads nothing of it but asks for the same addresses in the same order: the head words, the
 * bank array of the file, the instrument array of the first bank and the sound count of its first instrument. */
static void touches(GuestBank *guest)
{
    const uint32_t base = 0x80000000u;
    MixerBank *with_file = make_bank_with_file_head(base + FILE_);
    assert(with_file);
    audio_game_players_control(with_file, guest, sizeof guest->bytes);
    touched_count = 0;
    rw_audio_touch_container(0);
    {
        const unsigned int want[] = {base + 4, base + FILE_ + 4};
        assert(in_order(want, 2));
    }
    touched_count = 0;
    rw_audio_touch_container(1);
    {
        const unsigned int want[] = {base + BANK + 12, base + INST + 14};
        assert(in_order(want, 2));
    }
    assert(!audio_game_players_control(NULL, guest, sizeof guest->bytes)); /* no tree: nothing is asked for */
    touched_count = 0;
    rw_audio_touch_container(0);
    rw_audio_touch_container(1);
    assert(touched_count == 0);
    mixer_bank_free(with_file);
}
#endif

/* What the game's sound context start and note start ask of the native bank instead of reading RDRAM. */
static void queries(GuestBank *guest)
{
#if __SIZEOF_POINTER__ > 4
    const uint32_t base = 0x80000000u;
#else
    const uint32_t base = (uint32_t)(uintptr_t)guest;
#endif
    (void)guest;
    assert(rw_audio_control_word(0) == 1 && rw_audio_control_word(1) == FILE_ && rw_audio_control_word(3) == 0);
    assert(rw_audio_control_word(4) == 0 && rw_audio_control_word(0xFFFFFFFFu) == 0);
    uint32_t font = rw_audio_control_font();
    assert(font == base + BANK);
    assert(rw_audio_control_file_bank(base + FILE_) == base + BANK);
    assert(rw_audio_control_file_bank(0) == 0 && rw_audio_control_file_bank(base + FILE_ + 4) == 0);
    assert(rw_audio_control_sound_count(font) == 1);
    assert(rw_audio_control_sound_count(0) == 0 && rw_audio_control_sound_count(font + 4) == 0);
    assert(rw_audio_control_sound(font, 0) == base + SOUND);
    assert(rw_audio_control_sound(font, 1) == 0 && rw_audio_control_sound(font, -1) == 0);
    assert(rw_audio_control_sound(font, 0x7FFFFFFF) == 0 && rw_audio_control_sound(0, 0) == 0);
    assert(rw_audio_control_sound(font + 4, 0) == 0);
}

static void *requested_player;
static unsigned context_ticks;

/* No scheduler runs here: no step is active, so every page is in and no resume comes. */
int n64c_native_task_pages_ready(const void *start, size_t bytes)
{
    (void)start;
    (void)bytes;
    return 1;
}

int n64c_native_task_take_page_wait(void) { return 0; }
int g_audioPumpDeferred;
void SoundElement_ResumeMusic(void) {}

void SoundElement_UpdateContext(void)
{
    context_ticks++;
    if (requested_player) {
        rw_audio_csp_play(requested_player);
        requested_player = NULL;
    }
}

static void music(GuestBank *guest)
{
    const uint8_t track[] = {
        0, 0xc0, 0,
        0, 0x90, 59, 127, 1, /* outside the key region */
        1, 60, 127, 10,
        1, 0xa0, 60, 64,
        1, 0xd0, 32,
        1, 0xff, 0x2f
    };
    struct {
        uint32_t directory[4];
        AudioReleaseSequenceHeader header;
        uint8_t track[sizeof track];
    } pack = {
        .directory = {2, 16, 16, 16 + 68 + sizeof track},
        .header = {.offset = {68}, .division = 500},
    };
    memcpy(pack.track, track, sizeof track);
    int player;
    uint32_t view[4];
#if __SIZEOF_POINTER__ > 4
    /* the game's record names the player by a handle word: the same player as its native object, and a stale word names none */
    handle_target = &player;
    void *word = (void *)(uintptr_t)0xCA010001u, *signed_word = (void *)(uintptr_t)(int64_t)(int32_t)0xCA010001u;
    rw_audio_csp_new((void *)(uintptr_t)0xCA010009u, NULL);
    assert(!rw_audio_csp_state(word));
    rw_audio_csp_new(word, NULL);
    assert(!rw_audio_csp_state(word) && !rw_audio_csp_state(signed_word) && !rw_audio_csp_state((void *)(uintptr_t)0xCA010009u));
    rw_audio_csp_new(&player, NULL); /* the same object, not a second player */
#else
    rw_audio_csp_new(&player, NULL);
#endif
    rw_audio_cseq_new(view, &pack.header, pack.directory, 1);
#if __SIZEOF_POINTER__ > 4
    /* a sequence named by a handle word reads the same record, and a stale word sets nothing and does not read the word */
    sequence_target = view;
    rw_audio_csp_set_seq(&player, (void *)(uintptr_t)0xCA010009u);
    rw_audio_csp_set_seq(&player, (void *)(uintptr_t)0xCA010002u);
#else
    rw_audio_csp_set_seq(&player, view);
#endif
    rw_audio_csp_set_bank(&player, guest->bytes + BANK);
    requested_player = &player;
    assert(!rw_audio_csp_state(&player));
    audio_game_players_step(NULL, 0);
    assert(context_ticks == 1 && rw_audio_csp_state(&player));
#if __SIZEOF_POINTER__ > 4
    assert(rw_audio_csp_state(word) && !rw_audio_csp_state((void *)(uintptr_t)0xCA010009u));
#endif
    float pcm[20];
    audio_game_players_step(pcm, 10);
    assert(context_ticks == 2 && pcm[0] == 0 && pcm[1] == 0 && pcm[2] > 0 && pcm[3] > 0);
    /* Four source frames at unity pitch, even with a 2x bank metadata rate. */
    assert(pcm[6] > 0 && pcm[8] > 0 && pcm[10] == 0);
    assert(pcm[4] > pcm[2] * 0.25f && pcm[4] < pcm[2] * 0.26f);
    assert(pcm[6] > pcm[2] * 0.063f && pcm[6] < pcm[2] * 0.064f);
    assert(!rw_audio_csp_state(&player));
}

/* The game sets a sequence while its pager still fills the pack: the bytes read then are the pager's blank fill, and
 * the song opens when it plays, from the bytes the pager has laid by then (live game log: "invalid compact sequence
 * (2992 bytes ...)" with the song fine a moment later). */
static void music_bytes_arrive_late(GuestBank *guest)
{
    const uint8_t track[] = {0, 0xc0, 0, 0, 0x90, 60, 127, 10, 1, 0xff, 0x2f};
    struct {
        uint32_t directory[4];
        AudioReleaseSequenceHeader header;
        uint8_t track[sizeof track];
    } pack = {.directory = {2, 16, 16, 16 + 68 + sizeof track}};
    int player;
    uint64_t view[4];
    memset(&pack.header, 0x20, sizeof pack.header + sizeof pack.track);
    rw_audio_csp_new(&player, NULL);
    rw_audio_cseq_new(view, &pack.header, pack.directory, 1);
    rw_audio_csp_set_seq(&player, view);
    rw_audio_csp_set_bank(&player, guest->bytes + BANK);
    pack.header = (AudioReleaseSequenceHeader){.offset = {68}, .division = 500};
    memcpy(pack.track, track, sizeof track);
    requested_player = &player;
    audio_game_players_step(NULL, 0);
    assert(rw_audio_csp_state(&player));
}

static void replace_dialogue(void *player)
{
    const ALSound_s *dialogue = (const ALSound_s *)dialogue_sample_record;
    int16_t first = rw_audio_snd_alloc_streamed(player, dialogue);
    int16_t second = rw_audio_snd_alloc_streamed(player, dialogue);
    assert(first >= 0 && second >= 0);
    float full[2], pcm[2];

    rw_audio_snd_select(player, first);
    blocks = 2;
    rw_audio_snd_play(player);
    audio_game_players_render(full, 1);
    assert(blocks == 1 && full[0] > 0);

    rw_audio_snd_select(player, second);
    dialogue_level = 8000;
    blocks = 1;
    rw_audio_snd_play(player);
    assert(blocks == 1);
    rw_audio_snd_select(player, first);
    assert(!rw_audio_snd_state(player));
    rw_audio_snd_select(player, second);
    assert(rw_audio_snd_state(player));

    rw_audio_snd_pitch(player, 2);
    rw_audio_snd_pitch(player, NAN);
    rw_audio_snd_pitch(player, 257);
    rw_audio_snd_vol(player, 16384);
    for (unsigned i = 0; i < 3; i++) {
        audio_game_players_render(pcm, 1);
        assert(blocks == 0);
        if (i < 2) assert(pcm[0] > full[0] * 0.124f && pcm[0] < full[0] * 0.126f);
        else assert(pcm[0] == 0 && pcm[1] == 0);
    }
    rw_audio_snd_stop(player);
    assert(!rw_audio_snd_state(player));
    rw_audio_snd_dealloc(player, first);
    rw_audio_snd_dealloc(player, second);
}

/* The kind is the allocator's word, not the sound's address: any record allocated as streamed is fed by the decoder, and the
 * record the dialogue used, allocated as a plain sound, is a bank sound no bank holds and starts nothing. */
static char other_stream_record[4];
static void stream_kind(void *player)
{
    const int16_t streamed = rw_audio_snd_alloc_streamed(player, (const ALSound_s *)other_stream_record);
    const int16_t plain = rw_audio_snd_alloc(player, (const ALSound_s *)dialogue_sample_record);
    assert(streamed >= 0 && plain >= 0);
    rw_audio_snd_select(player, streamed);
    blocks = 1;
    rw_audio_snd_play(player);
    assert(rw_audio_snd_state(player));
    rw_audio_snd_select(player, plain);
    blocks = 1;
    rw_audio_snd_play(player);
    assert(!rw_audio_snd_state(player) && blocks == 1);
    rw_audio_snd_dealloc(player, streamed);
    rw_audio_snd_dealloc(player, plain);
}

static void sound(GuestBank *guest)
{
    int player;
    const int32_t count[] = {2};
    rw_audio_snd_new(&player, count);
    const ALSound_s *record = (const ALSound_s *)(guest->bytes + SOUND);
    int16_t first = rw_audio_snd_alloc(&player, record);
    int16_t second = rw_audio_snd_alloc(&player, record);
    assert(first == 0 && second == 1 && rw_audio_snd_alloc(&player, record) == -1);
    rw_audio_snd_select(&player, first);
    rw_audio_snd_priority(&player, second, 1);
    rw_audio_snd_pan(&player, 0);
    rw_audio_snd_play(&player);
    assert(rw_audio_snd_state(&player));
    rw_audio_snd_select(&player, second);
    rw_audio_snd_play(&player);
    assert(!rw_audio_snd_state(&player));
    float pcm[8];
    audio_game_players_render(pcm, 1);
    assert(pcm[0] > 0 && pcm[1] == 0);
    rw_audio_snd_select(&player, first);
    rw_audio_snd_stop(&player);
    audio_game_players_render(pcm, 3);
    assert(pcm[2] > 0 && pcm[4] == 0);
    assert(!rw_audio_snd_state(&player));
    rw_audio_snd_dealloc(&player, first);
    first = rw_audio_snd_alloc_streamed(&player, (const ALSound_s *)dialogue_sample_record);
    assert(first == 0);
    rw_audio_snd_select(&player, first);
    blocks = 2;
    rw_audio_snd_play(&player);
    assert(blocks == 2 && rw_audio_snd_state(&player));
    audio_game_players_render(pcm, 1);
    assert(pcm[0] > 0 && pcm[1] > 0);
    assert(blocks == 1);
    float tail[2 * 512];
    audio_game_players_render(tail, 512);
    assert(blocks == 0 && !rw_audio_snd_state(&player));
    assert(tail[2 * 255] > 0 && tail[2 * 511] == 0);
    rw_audio_snd_dealloc(&player, first);
    rw_audio_snd_dealloc(&player, second);
    replace_dialogue(&player);
    stream_kind(&player);
}

int main(int argc, char **argv)
{
    MixerBank *bank = make_bank();
    MixerSynth *synth = mixer_synth_create(1, 0, 0);
    assert(bank && synth);
    MixerHandles *handles = mixer_handles_create(synth, 1, 0, 0);
    assert(handles);
    GuestBank guest = {0};
#if __SIZEOF_POINTER__ > 4
    guest_base = (uintptr_t)&guest;
    guest_size = sizeof guest;
#endif
    audio_game_players_init(synth, handles, 1000);
    audio_game_players_control(bank, &guest, sizeof guest);
    assert(argc == 1 || (argc == 2 && strcmp(argv[1], "sequence-pitch") == 0));
    if (argc == 1) {
        queries(&guest);
        sound(&guest);
    }
    music(&guest);
    music_bytes_arrive_late(&guest);
#if __SIZEOF_POINTER__ > 4
    if (argc == 1) touches(&guest);
#endif
    audio_game_players_close();
    assert(rw_audio_control_font() == 0 && rw_audio_control_sound_count(1) == 0 && rw_audio_control_word(1) == 0);
    /* a bank that failed to decode answers nothing */
    audio_game_players_control(NULL, &guest, sizeof guest);
    assert(rw_audio_control_font() == 0 && rw_audio_control_sound_count(1) == 0 && rw_audio_control_sound(1, 0) == 0);
    audio_game_players_close();
    mixer_handles_destroy(handles);
    mixer_synth_destroy(synth);
    mixer_bank_free(bank);
}
