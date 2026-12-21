#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SOUNDVOICEPOOL.H"
#include "COMMON/AUDIO_CONTEXT.H"
#include "COMMON/AUDIO_LOADDECODEDSAMPLES.H"

GameAudioContext g_soundElementContext;
SoundVoicePool g_soundVoicePoolGlobalState;
s16 g_voiceAttenuationTable[91];
QueueRec g_dialogDecodeStreamRecord;
static ALEnvelope envelope = {0, 0, 0, 127, 127};
static ALKeyMap keyMap = {0, 127, 41, 41, 41, 0};
ALSound_s g_dialogDefaultSample = {&envelope, &keyMap, &g_dialogDecodeStreamRecord, 64, 63, 0};

DecodeState g_audioSampleDecodeState;
s16 g_audioDecodedSampleSlots[6][256];
u16 gPackedBitsLeft, gPackedWord;
u16 g_audioDecodeBitBuffer, g_audioDecodeBitsLeft;
s16 g_audioDecodeFrameHeaderRead;
u16 g_audioDecodeScaleTable[16];
FftTables g_audioTransformBandTables;
void *g_audioTransformFftTable;
s16 g_audioTransformTablesInitialized;
float g_audioTransformSines[128], g_audioTransformCosines[128];
float g_audioTransformSums[128], g_audioTransformDifferences[128];
f32 g_audioTransformZeros[128];
s16 g_audioTransformFirstUpperBand = 256;

u16 gPackedBitMasks[17] = {
    0, 1, 3, 7, 15, 31, 63, 127,
    255, 511, 1023, 2047, 4095, 8191, 16383, 32767,
    65535,
};
u16 gPackedSignBits[17] = {
    0, 1, 2, 4, 8, 16, 32, 64,
    128, 256, 512, 1024, 2048, 4096, 8192, 16384,
    32768,
};
u16 g_audioTransformBandEnds[16] = {
    4, 8, 12, 18, 25, 33, 44, 53,
    63, 75, 89, 105, 126, 149, 185, 256,
};
f32 g_audioTransformBandSteps[64] = {
    1.81458618e-05f, 2.15791861e-05f, 2.56621224e-05f, 3.05175781e-05f, 3.62917199e-05f, 4.31583721e-05f, 5.13242449e-05f, 6.10351562e-05f,
    7.25834398e-05f, 8.63167443e-05f, 0.00010264849f, 0.000122070312f, 0.000172633489f, 0.00014516688f, 0.000205296979f, 0.000244140625f,
    0.000290333759f, 0.000345266977f, 0.000410593959f, 0.00048828125f, 0.000580667518f, 0.000690533954f, 0.000821187918f, 0.0009765625f,
    0.00116133515f, 0.00138106791f, 0.00164237584f, 0.001953125f, 0.00232267007f, 0.00276213582f, 0.00328475167f, 0.00390625f,
    0.00464534014f, 0.00552427163f, 0.00656950334f, 0.0078125f, 0.00929068029f, 0.0110485433f, 0.0131390058f, 0.015625f,
    0.0185813606f, 0.0220970865f, 0.0262780134f, 0.03125f, 0.0371627212f, 0.0441941731f, 0.0525560267f, 0.0625f,
    0.0743254423f, 0.0883883461f, 0.105112053f, 0.125f, 0.148650885f, 0.176776707f, 0.210224107f, 0.25f,
    0.297301769f, 0.353553385f, 0.420448214f, 0.5f, 0.594603539f, 0.707106769f, 0.840896428f, 1.0f,
};
float g_audioTransformCoefficientStep = 4.0f;
float g_audioTransformCoefficientOffset = 1.0f;
float g_audioTransformPrimaryScale = 0.00306796166f;
float g_audioTransformSecondaryScale = 0.0122718466f;
float g_audioTransformTertiaryScale = 6.28318548f;
float g_audioTransformOutputGain = 3.05175781e-05f;

extern DecodeNode g_huffmanSignedSmallNodes[];
extern DecodeNode g_huffmanDeltaSingleZeroRunNodes[];
extern DecodeNode g_huffmanDeltaFiveZeroRunNodes[];
extern DecodeNode g_huffmanDeltaNineZeroRunNodes[];
extern DecodePhrase g_huffmanSingleZeroRuns[], g_huffmanFiveZeroRuns[], g_huffmanNineZeroRuns[];

static DecodeTable tables[] = {
    {.width = 16, .tree = g_huffmanSignedSmallNodes},
    {.width = 16, .phrases = g_huffmanSingleZeroRuns, .tree = g_huffmanDeltaSingleZeroRunNodes},
    {.width = 16, .phrases = g_huffmanFiveZeroRuns, .tree = g_huffmanDeltaFiveZeroRunNodes},
    {.width = 16, .phrases = g_huffmanNineZeroRuns, .tree = g_huffmanDeltaNineZeroRunNodes},
};

DecodeBlock g_audioDecodeBlock[] = {
    {1, 0, 16, 0, &tables[0]},
    {0, 0, 35, 0, &tables[1]},
    {0, 35, 89, 0, &tables[2]},
    {0, 124, 132, 0, &tables[3]},
};

s32 Audio_InitDecodeStream(void *sequence, s32 sampleRate, s32 *rate)
{
    s32 *header = sequence;
    DecodeState *stream = &g_audioSampleDecodeState;
    stream->source = sequence;
    stream->first = header[0];
    stream->count = stream->second = header[1];
    stream->third = header[2];
    stream->cursor = header + 3;
    gPackedWord = gPackedBitsLeft = 0;
    g_audioDecodeBitBuffer = g_audioDecodeBitsLeft = 0;
    g_audioDecodeFrameHeaderRead = 0;
    g_audioDecodeBlock[0].offset = 0;
    *rate = stream->first;
    return (s32)((s64)stream->count * 256 * 1000000 / sampleRate);
}

CLoopingSoundData g_spatialSoundPoolNodes[15];
