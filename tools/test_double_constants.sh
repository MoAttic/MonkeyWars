#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Compile the real double-constant data definitions (gcc -m32) and pin every
# object byte to the cartridge big-endian double/word slots.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
SOURCE="$ROOT"
WORK=""
CC="${CC:-gcc}"

while [ $# -gt 0 ]; do
    case "$1" in
        --work) WORK="$2"; shift 2 ;;
        --source) SOURCE="$2"; shift 2 ;;
        --compiler) CC="$2"; shift 2 ;;
        *) echo "unknown arg: $1" >&2; exit 2 ;;
    esac
done
[ -n "$WORK" ] || WORK=$(mktemp -d "${TMPDIR:-/tmp}/double-constants.XXXXXX")
mkdir -p "$WORK"
GAME="$SOURCE/code/game"

grep -Fq 'converted += g_actorAnimationUnsignedConversionBias;' \
    "$GAME/src/AI/NAV/ACTOR/ACTOR_UPDATEACTORSTATEANIMATION.c" || {
    echo "missing g_actorAnimationUnsignedConversionBias reader" >&2; exit 1
}

SPEC="$WORK/spec.tsv"
cat > "$SPEC" <<'EOF'
g_Actor_UpdateActorStateAnimationConstantWords	src/AI/NAV/ACTOR/ACTOR_UPDATEACTORSTATEANIMATION_DATA.c	d41F0000000000000
k_AudioChooseweightedsoundvariantEncodedWords	src/ENGINE/AUDIO/AUDIOWORLD/AUDIO_CHOOSEWEIGHTEDSOUNDVARIANT.c	d41F0000000000000
g_EnvWords3	src/DATA/OVL1_C/ENV/ENV.c	d0000000000000000 d3FF0000000000000 d3FE0000000000000 d3FE0000000000000 d0000000000000000
g_alCSeqSecToTicksConstantWords	src/DATA/AUDIO_SEQUENCE_DATA/CSEQ/CSEQ.c	d41F0000000000000 w49742400
k_AlcseqsectoticksEncodedWords	src/DATA/OVERLAYS/THREE/RESOURCES/ALCSEQSECTOTICKS_DATA.c	d41F0000000000000 w4F000000
k_cseqFloatConstantWords	src/DATA/AUDIO_SEQUENCE_DATA/COMPACT_SEQUENCE_CONSTANTS/CSEQ.c	d41F0000000000000 w3F800000
g_alCSeqTicksToSecConstantsUsRev1	src/DATA/AUDIO_SEQUENCE_DATA/COMPACT_SEQUENCE_TICKS_TO_SECONDS/CSEQ.c	d41F0000000000000 d41F0000000000000 w49742400
g_audio_LoadDialogMetadataConstantWords	src/ENGINE/AUDIO/RAXPLAYER/RAXPLAYER.c	d41F0000000000000 w3C23D70A
g_alFxNewConstantWords_us_rev1	src/DATA/OVL1_C/AUDIO_DRIVER_LINK_GAP/DRVRNEW.c	d41F0000000000000 w36C1D168 w3F800000 d3F10000000000000
g_formatFloatingPointDoubleConstantsUsRev1	src/MENU/GFX/PRINTF/GFX_FORMATFLOATINGPOINT_DATA.c	d0000000000000000 d412E848000000000 d4024000000000000 d3FF0000000000000 d3FB999999999999A d3FF0000000000000 d3FE0000000000000 d0000000000000000 d3F1A36E2E0000000 d3FF0000000000000 d4024000000000000 d0000000000000000 d41DFFFFFFFC00000 d3FE0000000000000 d3FB999999999999A d3FA999999FFFFFFF d4024000000000000 d4024000000000000 d3FB99999A0000000 d0000000000000000 d3FF0000000000000 d4024000000000000 d3FB999999999999A d3FE0000000000000 d3FF0000000000000 d4024000000000000 d3FB999999999999A d4024000000000000
g_DrvrnewWords1	src/DATA/OVL1_C/DRVRNEW/DRVRNEW.c	d3F10000000000000
g_Menu_DrawScreenStackConstantWords_us_rev1	src/UI/SMOS/MENU/SEND/MENU_DRAWSCREENSTACK_DATA.c	d408F400000000000
k_Polytrak2ReadquantizedstreamvalueEncodedWordsBlock1	src/ENGINE/ANIM/POLYTRAK2/POLYTRAK2_READQUANTIZEDSTREAMVALUE_DATA.c	d41F0000000000000
g_Rumble_SamplePackedFloatRangeConstantsUsRev1	src/ENGINE/PARTICLE/RUMBLE_SAMPLEPACKEDFLOATRANGE_DATA.c	d41F0000000000000 w38000100
k_Polytrak2ReadquantizedstreamvalueEncodedWords	src/ENGINE/ANIM/POLYTRAK2/POLYTRAK2_READQUANTIZEDSTREAMVALUE_DATA.c	d41F0000000000000
g_packedScalarUnsignedBias_StorageWords	src/ENGINE/ANIM/POLYTRAK2/POLYTRAK2_DECODESCALARSAMPLES_DATA_DATA.c	d41F0000000000000
k_Polytrak2ReadquantizedstreamvalueEncodedWordsBlock2	src/ENGINE/ANIM/POLYTRAK2/POLYTRAK2_READQUANTIZEDSTREAMVALUE_DATA.c	d41F0000000000000
k_SmSmngrEncodedWords	src/UI/SMOS/SM_SMNGR/SM_SMNGR.c	d408F400000000000
k_Graphu64NegatewrappedvalueEncodedWords	src/ENGINE/GRAPHU64/GRAPHU64_NEGATEWRAPPEDVALUE_DATA.c	d41F0000000000000 w38000100
k_saveFloatConstantWordsBlock1	src/DATA/OVL1_C/SAVE.c	d41F0000000000000 w36C1D168
g_rootMotionRestartUnsignedBias_StorageWords	src/ENGINE/ANIM/GASTATE/GASTATE_DATA.c	d41F0000000000000 d41F0000000000000 d41F0000000000000 d41F0000000000000 d41F0000000000000 w38C9116D w38C9116D
k_Polytrak2SamplevectortrackEncodedWords	src/ENGINE/ANIM/POLYTRAK2/POLYTRAK2_SAMPLEVECTORTRACK_DATA.c	d41F0000000000000 d41F0000000000000 d41F0000000000000 d41F0000000000000 d41F0000000000000 d41F0000000000000 d41F0000000000000 d41F0000000000000 d41F0000000000000 d41F0000000000000 w3F800000
g_sampleTrackUnsignedConversionBias_StorageWords	src/ENGINE/ANIM/POLYTRAK2/SAMPLE_TRACK_UNSIGNED_CONVERSION_BIAS_DATA.c	d41F0000000000000 d41F0000000000000
g_SmSmngr_InitializeScreenManagerConstantWords	src/UI/SMOS/SM_SMNGR/SMSMNGR_INITIALIZESCREENMANAGER_DATA.c	d408F400000000000
k_SndplayerEncodedWordsBlock1	src/DATA/FRONTEND/C/CONSTANTS/SNDPLAYER_DATA.c	d41DFFFFFFFC00000
k_TrackDrawtrackoverlayEncodedWords	src/MENU/TRACK_ANGLES/TRACK_DRAWTRACKOVERLAY_DATA.c	d41F0000000000000 w4F000000 w3F800000 w437F0000 w4F000000 w437F0000 w4F000000 w437F0000 w4F000000 w437F0000 w4F000000
k_TrackDrawtrackoverlayEncodedWordsBlock1	src/DATA/RSP/RSP/TRACK_DRAWTRACKOVERLAY_DATA.c	d41F0000000000000 w4F000000
g_videoScaleUnsignedBias_StorageWords	src/DATA/FRONTEND/C/CONSTANTS/VIDEO_SCALE_UNSIGNED_BIAS_DATA.c	d41F0000000000000 w4F000000
k_xplusParsedecimaldoubleDataFloatConstantWords	src/UI/X_FILES/X_PLUS/XPLUS_PARSEDECIMALDOUBLE_DATA.c	d3FF0000000000000 d0000000000000000 dBFF0000000000000 d0000000000000000 d4024000000000000 d0000000000000000 d4024000000000000 d3FF0000000000000 dBFF0000000000000 d0000000000000000 d4024000000000000 d403E000000000000 d0000000000000000 d3FF0000000000000 d4024000000000000 d4024000000000000 d0000000000000000
k_gskyGetmeanviewdistanceDataFloatConstantWords	src/CAMERA/GSKY/GSKY_GETMEANVIEWDISTANCE_DATA.c	d41F0000000000000
k_xmathEvaluatereciprocalsquarerootDataFloatConstantWordsBlock4	src/UI/X_FILES/X_MATH/XMATH_EVALUATERECIPROCALSQUAREROOT_DATA.c	d4330000000000000 d0000000000000000 d3FF0000000000000 d3FF0000000000000
k_xmathSubtractanglescenteredDataFloatConstantWords	src/UI/X_FILES/X_MATH/XMATH_SUBTRACTANGLESCENTERED_DATA.c	d401921FB80000000 w40C90FDC w40C90FDC w40490FDB
k_xmathSubtractanglescenteredDataFloatConstantWordsBlock1	src/UI/X_FILES/X_MATH/XMATH_SUBTRACTANGLESCENTERED_DATA.c	w40490FDB w41C90FDC wC1C90FDC d401921FB80000000 w40C90FDC w40C90FDC w40490FDB
k_xmathSplitdoubleexponentDataZeroWords	src/UI/X_FILES/X_MATH/XMATH_SPLITDOUBLEEXPONENT_DATA.c	d0000000000000000
k_xmathEvaluateexponentialdoubleDataConstantWords	src/UI/X_FILES/X_MATH/XMATH_EVALUATEEXPONENTIALDOUBLE_DATA.c	dBBDFFFFFA0000001 d3BDFFFFFA0000001 d3FF0000000000000 d3FF7154760000000 d3FE0000000000000 d3FE6300000000000 d3F2BD01060000001 d3EF152A460000000 d3F7C70E460000000 d3F403F9960000000 d3FAC718E80000000 d3FD0000000000000
k_xmathEvaluatereciprocalsquarerootDataFloatConstantWordsBlock3	src/UI/X_FILES/X_MATH/XMATH_EVALUATERECIPROCALSQUAREROOT_DATA.c	d4330000000000000 d0000000000000000 d3FF0000000000000
k_xmathEvaluatereciprocalsquarerootDataFloatConstantWordsBlock5	src/UI/X_FILES/X_MATH/XMATH_EVALUATERECIPROCALSQUAREROOT_DATA.c	d4330000000000000 d0000000000000000 d3FF0000000000000
k_xmathEvaluatereciprocalsquarerootDataConstantWordsBlock5	src/UI/X_FILES/X_MATH/XMATH_EVALUATERECIPROCALSQUAREROOT_DATA.c	d3FDBCB7B1FFFFFFF
k_xmathWrapanglepositiveDataFloatConstantWords	src/UI/X_FILES/X_MATH/XMATH_WRAPANGLEPOSITIVE_DATA.c	d401921FB80000000 w40C90FDC w40C90FDC
k_xMathConstantWords	src/UI/X_FILES/X_MATH/XMATH_DOUBLE_SPECIAL_VALUE_WORDS.c	d7FF0000000000000 d3FF0000000000000 d3FF0000000000000
EOF

SRC="$WORK/double_constants.c"
EXP="$WORK/expected.txt"

awk -F '\t' -v game="$GAME" -v c_out="$SRC" -v exp_out="$EXP" '
function rev_bytes(hex,    out, i, n) {
    hex = tolower(hex); n = length(hex); out = ""
    for (i = n - 1; i >= 1; i -= 2) out = out substr(hex, i, 2)
    return out
}
BEGIN {
    print "#include <stdio.h>" > c_out
}
{
    nm = $1; unit = $2; slots = $3
    fpath = game "/" unit
    txt = ""
    while ((getline line < fpath) > 0) txt = txt line "\n"
    close(fpath)
    # Find definition: ^const (double|struct {[^}]*}) <nm>(\[[0-9]+\])? = {\n...\n};
    nlines = split(txt, lines, "\n")
    found = 0; def = ""
    for (i = 1; i <= nlines; i++) {
        if (lines[i] ~ ("^const double " nm "(\\[[0-9]+\\])? = \\{$")) {
            def = lines[i]
            for (j = i + 1; j <= nlines; j++) {
                def = def "\n" lines[j]
                if (lines[j] == "};") { found = 1; break }
            }
            break
        }
        if (lines[i] ~ /^const struct \{/) {
            buf = lines[i]
            matched_head = 0
            for (j = i; j <= nlines; j++) {
                if (j > i) buf = buf "\n" lines[j]
                if (lines[j] ~ ("\\} " nm "(\\[[0-9]+\\])? = \\{$")) { matched_head = 1; break }
                if (lines[j] == "};") break
            }
            if (matched_head) {
                for (k = j + 1; k <= nlines; k++) {
                    buf = buf "\n" lines[k]
                    if (lines[k] == "};") { found = 1; def = buf; break }
                }
                break
            }
        }
    }
    if (!found) {
        print nm " must be defined as double / struct in " unit > "/dev/stderr"
        exit 1
    }
    print def > c_out
    names[++ncount] = nm
    ns = split(slots, sa, /[ \t]+/)
    raw = ""
    for (i = 1; i <= ns; i++) {
        raw = raw rev_bytes(substr(sa[i], 2))
    }
    print nm, raw > exp_out
}
END {
    print "#define g_actorAnimationUnsignedConversionBias g_Actor_UpdateActorStateAnimationConstantWords[0]" > c_out
    print "static int ended(int counter, int threshold, float limit) {" > c_out
    print "    int difference = counter - threshold;" > c_out
    print "    double converted = difference;" > c_out
    print "    if (difference < 0) converted += g_actorAnimationUnsignedConversionBias;" > c_out
    print "    return (float)converted <= limit;" > c_out
    print "}" > c_out
    print "static void dump(const char *name, const void *object, unsigned size) {" > c_out
    print "    const unsigned char *bytes = (const unsigned char *)object;" > c_out
    print "    unsigned i;" > c_out
    print "    printf(\"%s \", name);" > c_out
    print "    for (i = 0; i < size; i++) printf(\"%02x\", bytes[i]);" > c_out
    print "    printf(\"\\n\");" > c_out
    print "}" > c_out
    print "int main(void) {" > c_out
    for (i = 1; i <= ncount; i++)
        printf "    dump(\"%s\", &%s, sizeof(%s));\n", names[i], names[i], names[i] > c_out
    print "    if (ended(5, 9, 3.0f)) return 3;" > c_out
    print "    if (!ended(12, 9, 3.0f)) return 4;" > c_out
    print "    return 0;" > c_out
    print "}" > c_out
    close(c_out); close(exp_out)
}
' "$SPEC"

EXE="$WORK/double_constants"
"$CC" -m32 -Wall -Werror "$SRC" -o "$EXE"
"$EXE" > "$WORK/actual.txt"
diff -u "$EXP" "$WORK/actual.txt"
echo "double constants: ok"
