#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Class 3 audit: GUEST_SET / GUEST_STORE_AT must not store unpinned string literals or local/stack addresses on 64-bit.
set -eu

[ "$#" -eq 1 ] || { echo "usage: audit_class3_unpinned_set.sh ROOT" >&2; exit 2; }
ROOT=$1

tmp=$(mktemp)
trap 'rm -f -- "$tmp"' EXIT

find "$ROOT/code/game/src" -type f \( -name '*.c' -o -name '*.C' \) | LC_ALL=C sort |
    xargs grep -El 'GUEST_SET|GUEST_STORE_AT' > "$tmp" || true

[ -s "$tmp" ] || { echo "class3 unpinned GUEST_SET: 0 calls scanned, 0 HIGH"; exit 0; }

awk -v root="$ROOT/" -v listfile="$tmp" '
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
function check_file(    i, text, pos, mstart, mend, macro, depth, in_str, ch, argn, cur, args, val, v, amp, nm, sub_idx, prefix, pat_pin) {
    if (f_rel == "") return
    delete loc_arr; delete loc_ptr; delete is_local
    text = ""
    for (i = 1; i <= nlines; i++) {
        l = flines[i]
        text = (i == 1 ? l : text "\n" l)
        # Local declarations (indented)
        if (l ~ /^[ \t]+(static[ \t]+)?(const[ \t]+)?((const|volatile|struct|union|enum|unsigned|signed)[ \t]+)*[A-Za-z_][A-Za-z0-9_]*[ \t\*]+[A-Za-z_][A-Za-z0-9_]*[ \t]*(\[[^\]]*\])?[ \t]*[=;]/) {
            lhs = l; sub(/=.*$/, "", lhs)
            if (index(lhs, "(") == 0) {
                head = l; sub(/^[ \t]+/, "", head); sub(/[^A-Za-z0-9_].*$/, "", head)
                if (head != "return" && head != "else" && head != "goto" && head != "case" && head != "typedef" && head != "extern" && head != "sizeof") {
                    nm = lhs; arr = (index(nm, "[") > 0)
                    sub(/\[.*$/, "", nm); sub(/[ \t;]+$/, "", nm); sub(/^.*[ \t\*]/, "", nm)
                    if (nm ~ /^[A-Za-z_][A-Za-z0-9_]*$/) {
                        before_nm = lhs; sub(nm "[ \t]*(\\[.*)?[ \t;]*$", "", before_nm)
                        is_local[nm] = 1
                        loc_arr[nm] = arr
                        loc_ptr[nm] = (index(before_nm, "*") > 0)
                    }
                }
            }
        }
    }
    pos = 1
    while (match(substr(text, pos), /(^|[^A-Za-z0-9_])(GUEST_SET|GUEST_STORE_AT)[ \t]*\(/)) {
        mstart = pos + RSTART - 1
        frag = substr(text, mstart, RLENGTH)
        macro = (index(frag, "GUEST_STORE_AT") > 0 ? "GUEST_STORE_AT" : "GUEST_SET")
        i = mstart + RLENGTH
        depth = 1; in_str = ""; cur = ""; argn = 0; delete args
        while (i <= length(text) && depth > 0) {
            ch = substr(text, i, 1)
            if (in_str != "") {
                cur = cur ch
                if (ch == "\\") { i++; cur = cur substr(text, i, 1) }
                else if (ch == in_str) in_str = ""
            } else if (ch == "\"" || ch == "\047") {
                in_str = ch; cur = cur ch
            } else if (ch == "(" || ch == "[" || ch == "{") {
                depth++; cur = cur ch
            } else if (ch == ")" || ch == "]" || ch == "}") {
                depth--
                if (depth > 0) cur = cur ch
            } else if (ch == "," && depth == 1) {
                gsub(/^[ \t\n]+|[ \t\n]+$/, "", cur)
                args[++argn] = cur; cur = ""
            } else {
                cur = cur ch
            }
            i++
        }
        gsub(/^[ \t\n]+|[ \t\n]+$/, "", cur)
        args[++argn] = cur
        total_calls++
        pos = i

        val = (macro == "GUEST_SET" && argn == 2) ? args[2] : ((macro == "GUEST_STORE_AT" && argn == 3) ? args[3] : "")
        if (val == "" || index(val, "n64c_guest_pin") > 0) continue

        # Strip leading casts like (void *)
        v = val
        while (v ~ /^\([^)]*\)[ \t]*/) sub(/^\([^)]*\)[ \t]*/, "", v)
        if (substr(v, 1, 1) == "\"") {
            high++
            printf "HIGH\t%s\t%s\t%s\tstring literal\n", f_rel, macro, val
            continue
        }
        if (v ~ /^&?[ \t]*[A-Za-z_][A-Za-z0-9_]*[ \t]*(\[[^\]]*\])?[ \t]*$/) {
            amp = (substr(v, 1, 1) == "&")
            sub(/^&[ \t]*/, "", v)
            sub_idx = (index(v, "[") > 0)
            nm = v; sub(/[^A-Za-z0-9_].*$/, "", nm)
            if (!(nm in is_local)) continue
            if (!amp && !(loc_arr[nm] && !sub_idx && !loc_ptr[nm])) continue
            if (amp && sub_idx && loc_ptr[nm]) continue
            prefix = substr(text, 1, mstart - 1)
            pat_pin = "n64c_guest_pin[ \t]*\\([ \t]*(\\([^)]*\\)[ \t]*)?&?[ \t]*" nm "([^A-Za-z0-9_]|$)"
            if (prefix ~ pat_pin) continue
            high++
            printf "HIGH\t%s\t%s\t%s\taddress of stack or local static %s\n", f_rel, macro, val, nm
        }
    }
}
BEGIN {
    while ((getline f < listfile) > 0) {
        if (f != "") ARGV[ARGC++] = f
    }
    close(listfile)
}
FNR == 1 {
    check_file()
    in_blk = 0; sp = 0; active = 1; nlines = 0; delete flines
    f_rel = FILENAME
    if (index(f_rel, root) == 1) f_rel = substr(f_rel, length(root) + 1)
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
        flines[++nlines] = ""
        next
    }
    flines[++nlines] = (active ? line : "")
}
END {
    check_file()
    printf "class3 unpinned GUEST_SET: %d calls scanned, %d HIGH\n", total_calls + 0, high + 0
    exit (high > 0 ? 1 : 0)
}'
