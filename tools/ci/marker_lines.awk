# SPDX-License-Identifier: GPL-3.0-or-later
function emit(i) {
    sub(/\*\/.*/, "", text[i])
    print source "\t" i "\t" text[i]
    delete text[i]
}
FNR==1 {
    for (i in text) emit(i)
    source=FILENAME
}
{
    line=$0
    sub(/^[ \t]*(\/\*|\*|\/\/|#)[ \t]*/, "", line)
    for (i in text) {
        text[i]=text[i] " " line
        if (FNR-i==7 || index(line,"*/")) emit(i)
    }
    at=index($0,"TODO remove when")
    if (at) text[FNR]=substr($0,at)
}
END { for (i in text) emit(i) }
