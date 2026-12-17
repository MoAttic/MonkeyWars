#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Class 1 audit: an N64cGuestPtr global must not be redeclared as a host pointer on 64-bit.
set -eu

[ "$#" -eq 1 ] || { echo "usage: audit_class1_guest_globals.sh ROOT" >&2; exit 2; }
ROOT=$1

tmp=$(mktemp)
trap 'rm -f -- "$tmp" "$tmp.sorted"' EXIT

find "$ROOT/code/game/include" -type f \( -name '*.h' -o -name '*.H' \) > "$tmp"
find "$ROOT/code/game/src" -type f \( -name '*.c' -o -name '*.C' -o -name '*.h' -o -name '*.H' \) >> "$tmp"

LC_ALL=C sort "$tmp" > "$tmp.sorted"
awk -v root="$ROOT/" -v listfile="$tmp.sorted" '
function eval_ptr(expr,    op, n) {
    gsub(/^[ \t]+|[ \t]+$/, "", expr)
    if (expr !~ /^__SIZEOF_POINTER__[ \t]*(>=|<=|==|!=|>|<)[ \t]*[0-9]+$/) return -1
    sub(/^__SIZEOF_POINTER__[ \t]*/, "", expr)
    if (substr(expr, 1, 2) ~ /^(>=|<=|==|!=)$/) { op = substr(expr, 1, 2); n = substr(expr, 3) + 0 }
    else { op = substr(expr, 1, 1); n = substr(expr, 2) + 0 }
    if (op == ">") return (8 > n)
    if (op == ">=") return (8 >= n)
    if (op == "<") return (8 < n)
    if (op == "<=") return (8 <= n)
    if (op == "==") return (8 == n)
    if (op == "!=") return (8 != n)
    return -1
}
function strip_comments(line,    out, i, n, c, c2) {
    out = ""; i = 1; n = length(line)
    while (i <= n) {
        c = substr(line, i, 1); c2 = (i < n ? substr(line, i + 1, 1) : "")
        if (in_blk) {
            if (c == "*" && c2 == "/") { in_blk = 0; out = out "  "; i += 2 }
            else { out = out " "; i++ }
        } else if (c == "/" && c2 == "/") {
            break
        } else if (c == "/" && c2 == "*") {
            in_blk = 1; out = out "  "; i += 2
        } else {
            out = out c; i++
        }
    }
    return out
}
BEGIN {
    while ((getline f < listfile) > 0) {
        if (f != "") ARGV[ARGC++] = f
    }
    close(listfile)
}
FNR == 1 {
    in_blk = 0; sp = 0; active = 1
    rel = FILENAME
    if (index(rel, root) == 1) rel = substr(rel, length(root) + 1)
}
{
    line = strip_comments($0)
    if (line ~ /^[ \t]*#[ \t]*(if|ifdef|ifndef|elif|else|endif)([^A-Za-z0-9_]|$)/) {
        s = line; sub(/^[ \t]*#[ \t]*/, "", s)
        d = s; sub(/[ \t].*$/, "", d)
        rest = (index(s, " ") > 0 || index(s, "\t") > 0) ? s : ""
        sub(/^[^ \t]*[ \t]*/, "", rest)
        if (d == "if" || d == "ifdef" || d == "ifndef") {
            val = (d == "if" ? eval_ptr(rest) : -1)
            sp++; spar[sp] = active; sval[sp] = val
            active = (active && (val == -1 || val == 1))
        } else if (d == "elif" && sp > 0) {
            val = eval_ptr(rest)
            sval[sp] = val
            active = (spar[sp] && (val == -1 || val == 1))
        } else if (d == "else" && sp > 0) {
            active = (spar[sp] && (sval[sp] == -1 || sval[sp] == 0))
        } else if (d == "endif" && sp > 0) {
            active = spar[sp]; sp--
        }
        next
    }
    if (!active) next
    if (line ~ /^[ \t]/ || line == "") next
    s = line; sub(/[ \t]+$/, "", s)
    if (s == "" || substr(s, 1, 1) == "#") next
    if (s ~ /^(extern[ \t]+)?N64cGuestPtr[ \t]+[A-Za-z_][A-Za-z0-9_]*[ \t]*(\[[^\]]*\])?[ \t]*(=[^;]*)?;/) {
        nm = s; sub(/^(extern[ \t]+)?N64cGuestPtr[ \t]+/, "", nm)
        sub(/[^A-Za-z0-9_].*$/, "", nm)
        guest[nm] = 1
        if (!(nm in canon)) canon[nm] = rel ":" FNR
        next
    }
    if (s ~ /^(typedef|return|static)([^A-Za-z0-9_]|$)/) next
    lhs = s; sub(/=.*$/, "", lhs)
    if (index(lhs, "(") > 0) next
    if (s ~ /^(extern[ \t]+)?((const|volatile|struct|union|enum|unsigned|signed)[ \t]+)*[A-Za-z_][A-Za-z0-9_]*[ \t\*]+[A-Za-z_][A-Za-z0-9_]*[ \t]*(\[[^\]]*\])?[ \t]*(=[^;]*)?;/) {
        # Only care about host-pointer redeclarations (severity PTR)
        if (index(lhs, "*") > 0) {
            nm = lhs; sub(/\[.*$/, "", nm); sub(/[ \t;]+$/, "", nm); sub(/^.*[ \t\*]/, "", nm)
            if (nm ~ /^[A-Za-z_][A-Za-z0-9_]*$/) {
                pn++
                p_nm[pn] = nm; p_loc[pn] = rel ":" FNR; p_txt[pn] = s
            }
        }
    }
}
END {
    ng = 0; for (k in guest) ng++
    ptr = 0
    for (i = 1; i <= pn; i++) {
        if (p_nm[i] in guest) {
            ptr++
            printf "PTR\t%s\t%s\t%s\tcanonical %s\n", p_loc[i], p_nm[i], p_txt[i], canon[p_nm[i]]
        }
    }
    printf "class1 guest globals: %d N64cGuestPtr names, %d PTR redeclarations on 64 bit\n", ng, ptr
    exit (ptr > 0 ? 1 : 0)
}'
