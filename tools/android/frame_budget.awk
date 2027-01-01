# SPDX-License-Identifier: GPL-3.0-or-later
# Judges the frame times of a match in the log of a release, which com_perfLog 1 fills with one line a second.
# Usage: awk -f frame_budget.awk monkeywars.log
# It prints one line of name=value pairs for the chart, then each broken limit, and ends with 1 when a limit broke and with 2
# when the log holds no second of play. Only the seconds after the play started count, so the menu and the opening do not.
#
# A frame has 16.7 ms at 60 Hz. The slowest frames of a second get 3.3 ms more, since the display rounds them to its own beat,
# and 95 of 100 seconds have to keep that.
BEGIN {
    mean_most = 16.7; slow_most = 20
    slot = 0.1 # the width of a step of the histogram, in ms
}
# The number behind a key of a line.
function number(key,    at) {
    at = index($0, key)
    return at ? substr($0, at + length(key)) + 0 : 0
}
function limit(name, value, most) {
    if (value > most) {
        printf "over budget: %s %.1f, at most %.1f\n", name, value, most
        broken = 1
    }
}
/play started/ { playing = 1 }
playing && /^perf: t=/ && number(" pictures=") > 0 {
    seconds++
    pictures += number(" pictures=")
    spent += number(" pictures=") * number(" ms_avg=")
    i = int(number(" ms_p99=") / slot); slows[i]++; if (i > top) top = i
}
END {
    if (!seconds) {
        print "no verdict: the log holds no second of play, see com_perfLog"
        exit 2
    }
    for (i = 0; i <= top && seen < seconds * 0.95; i++)
        seen += slows[i]
    slow = i * slot
    printf "seconds=%d pictures=%d frame_mean_ms=%.1f frame_slow_ms=%.1f\n", seconds, pictures, spent / pictures, slow
    limit("frame_mean_ms", spent / pictures, mean_most)
    limit("frame_slow_ms", slow, slow_most)
    exit broken
}
