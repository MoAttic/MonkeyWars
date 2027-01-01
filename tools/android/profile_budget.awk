# SPDX-License-Identifier: GPL-3.0-or-later
# Judges a profiler run of a phone against the budget of a frame.
# Usage: awk -f profile_budget.awk spans.jsonl metrics.txt
# It prints one line of name=value pairs for the chart, then each broken limit, and ends with 1 when a limit broke and with 2
# when the run holds no frame or never closed. The first second of frames is the start of the game and does not count.
#
# The GPU has 16.7 ms for a frame at 60 Hz. The time between two frames is printed and not judged, since the timing of every
# function slows the processor. frame_budget.awk judges it in the log of a release.
# The draws and passes of a frame count the shadows too: 37 passes of the list and 67 batches in the Matchup flythrough, and
# at most 64 shadow tiles.
BEGIN {
    gpu_most = 16.7; draws_most = 500; passes_most = 80
    slot = 0.1 # the width of a step of the two histograms, in ms
}
# The number behind a key of a JSON line, or behind a name of a metric line.
function number(text, key,    at) {
    at = index(text, key)
    return at ? substr(text, at + length(key)) + 0 : 0
}
# The value that 95 of 100 frames stay under.
function p95(steps, top,    i, seen) {
    for (i = 0; i <= top; i++) {
        seen += steps[i]
        if (seen >= frames * 0.95)
            return (i + 1) * slot
    }
    return 0
}
function limit(name, value, most) {
    if (value > most) {
        printf "over budget: %s %.1f, at most %.1f\n", name, value, most
        broken = 1
    }
}
/^\{"Kind":"Frame"/ {
    if (number($0, "\"StartedNanoseconds\":") < 1e9)
        next
    frames++
    wall = number($0, "\"DurationNanoseconds\":") / 1e6
    gpu = number($0, "\"GpuNanoseconds\":") / 1e6
    draws = number($0, "\"Draws\":")
    passes = number($0, "\"Passes\":")
    spent += wall
    timed += gpu > 0
    i = int(wall / slot); walls[i]++; if (i > wall_top) wall_top = i
    i = int(gpu / slot); gpus[i]++; if (i > gpu_top) gpu_top = i
    if (draws > draws_top) draws_top = draws
    if (passes > passes_top) passes_top = passes
}
/^motech_gpu_readbacks_total / { readbacks = $2; closed = 1 }
END {
    if (!frames || !closed) {
        print "no verdict: the run holds " frames + 0 " frames and " (closed ? "its totals" : "no totals, the game did not end by itself")
        exit 2
    }
    gpu95 = p95(gpus, gpu_top); wall95 = p95(walls, wall_top)
    printf "frames=%d fps=%.1f wall_p95_ms=%.1f gpu_p95_ms=%.1f draws_max=%d passes_max=%d readbacks=%d\n",
        frames, frames * 1000 / spent, wall95, gpu95, draws_top, passes_top, readbacks
    if (!timed) {
        print "over budget: the driver gave no GPU time"
        broken = 1
    }
    limit("gpu_p95_ms", gpu95, gpu_most)
    limit("draws_max", draws_top, draws_most)
    limit("passes_max", passes_top, passes_most)
    limit("readbacks", readbacks, 0)
    exit broken
}
