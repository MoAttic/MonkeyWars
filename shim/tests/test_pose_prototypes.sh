#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verify every declaration and cast of the animation pose helpers matches its definition's 64-bit ABI classes.
set -eu

[ "$#" -eq 1 ] || { echo "usage: test_pose_prototypes.sh SOURCE_ROOT" >&2; exit 2; }
ROOT=$1

tmp=$(mktemp)
trap 'rm -f -- "$tmp"' EXIT

find "$ROOT/code/game/src" "$ROOT/code/game/include" -type f \( -name '*.c' -o -name '*.C' -o -name '*.h' -o -name '*.H' \) |
    LC_ALL=C sort |
    xargs grep -El 'Graphu64_InterpolateQuaternionArc|Graphu64_InterpolateVector|Polytrak2_ReadQuantizedFloatAndAdvance|Polytrak2_ScaleToRange' \
    > "$tmp" || true

awk '
function classify(param,    p, n, w, kind) {
    p = param
    gsub(/const[ \t]+/, "", p)
    gsub(/[ \t]+/, " ", p)
    gsub(/^ | $/, "", p)
    if (p == "" || p == "void") return ""
    if (index(p, "*") > 0 || index(p, "[") > 0) return "ptr"
    n = split(p, w, " ")
    if (n > 1) {
        kind = w[1]
        for (i = 2; i < n; i++) kind = kind " " w[i]
    } else {
        kind = w[1]
    }
    if (kind == "f32" || kind == "float" || kind == "f64" || kind == "double") return "float"
    if (kind == "s8" || kind == "u8" || kind == "s16" || kind == "u16" ||
        kind == "s32" || kind == "u32" || kind == "int" || kind == "unsigned" ||
        kind == "unsigned int" || kind == "long" || kind == "char" || kind == "short" ||
        kind == "s64" || kind == "u64") return "int"
    return "struct " kind
}
function sig_of(params,    i, ch, depth, cur, out, c) {
    depth = 0; cur = ""; out = ""
    for (i = 1; i <= length(params); i++) {
        ch = substr(params, i, 1)
        if (ch == "(") depth++
        else if (ch == ")") depth--
        if (ch == "," && depth == 0) {
            c = classify(cur)
            if (c != "") out = (out == "" ? c : out "," c)
            cur = ""
        } else {
            cur = cur ch
        }
    }
    c = classify(cur)
    if (c != "") out = (out == "" ? c : out "," c)
    return out
}
function is_active(    i) {
    for (i = 1; i <= sp; i++) {
        if (skind[i] == "wide" && !sact[i]) return 0
    }
    return 1
}
BEGIN {
    targets[1] = "Graphu64_InterpolateQuaternionArc"
    targets[2] = "Graphu64_InterpolateVector"
    targets[3] = "Polytrak2_ReadQuantizedFloatAndAdvance"
    targets[4] = "Polytrak2_ScaleToRange"
    for (i = 1; i <= 4; i++) want_name[targets[i]] = 1
}
FNR == 1 { sp = 0 }
{
    s = $0
    gsub(/^[ \t]+|[ \t]+$/, "", s)
    if (s ~ /^#if/) {
        sp++
        if (s ~ /^#if[ \t]+__SIZEOF_POINTER__[ \t]*>[ \t]*4[ \t]*$/) {
            skind[sp] = "wide"; sact[sp] = 1
        } else {
            skind[sp] = "other"; sact[sp] = 1
        }
        next
    }
    if (s ~ /^#else/ && sp > 0) {
        if (skind[sp] == "wide") sact[sp] = 0
        next
    }
    if (s ~ /^#endif/ && sp > 0) {
        sp--
        next
    }
    if (!is_active()) next

    for (ti = 1; ti <= 4; ti++) {
        nm = targets[ti]
        if (index($0, nm) == 0) continue
        # Prototype or definition
        pat = "^[ \t]*(extern[ \t]+)?(static[ \t]+)?[A-Za-z_][A-Za-z0-9_ \t\\*]*[ \t\\*]" nm "[ \t]*\\([^;{)]*\\)[ \t]*[;{]"
        if ($0 ~ pat) {
            head = $0
            sub(nm "[ \t]*\\(.*$", "", head)
            gsub(/^[ \t]+|[ \t]+$/, "", head)
            if (head !~ /(^|[ \t])return$/) {
                p = $0
                sub("^.*" nm "[ \t]*\\(", "", p)
                term = p
                sub(/^[^)]*\)[ \t]*/, "", term)
                term = substr(term, 1, 1)
                sub(/\).*$/, "", p)
                sg = sig_of(p)
                site_n++
                site_nm[site_n] = nm
                site_file[site_n] = FILENAME
                site_line[site_n] = FNR
                site_term[site_n] = term
                site_sig[site_n] = sg
                if (term == "{" && !(nm in def_sig)) def_sig[nm] = sg
            }
        }
        # Function pointer cast to helper
        cpat = "\\([ \t]*[A-Za-z_][A-Za-z0-9_ \t\\*]*\\([ \t]*\\*[ \t]*\\)[ \t]*\\([^)]*\\)[ \t]*\\)[ \t]*" nm "([^A-Za-z0-9_]|$)"
        if (match($0, cpat)) {
            frag = substr($0, RSTART, RLENGTH)
            sub(/^.*\([ \t]*\*[ \t]*\)[ \t]*\(/, "", frag)
            sub(/\)[ \t]*\).*$/, "", frag)
            sg = sig_of(frag)
            site_n++
            site_nm[site_n] = nm
            site_file[site_n] = FILENAME
            site_line[site_n] = FNR
            site_term[site_n] = "cast"
            site_sig[site_n] = sg
        }
    }
}
END {
    bad = 0
    for (ti = 1; ti <= 4; ti++) {
        nm = targets[ti]
        if (!(nm in def_sig)) {
            printf "%s has no definition under code/game\n", nm
            bad++
            continue
        }
        for (i = 1; i <= site_n; i++) {
            if (site_nm[i] == nm && site_sig[i] != def_sig[nm]) {
                printf "%s:%d declares %s as [%s], the definition takes [%s]\n", \
                    site_file[i], site_line[i], nm, site_sig[i], def_sig[nm]
                bad++
            }
        }
    }
    printf "pose prototypes: %d problem(s)\n", bad
    exit (bad > 0 ? 1 : 0)
}' $(cat "$tmp")
