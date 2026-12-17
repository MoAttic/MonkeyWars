#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Class 6 audit: check float/double/by-value-struct definitions against extern declarations on 64-bit.
set -eu

[ "$#" -ge 1 ] || { echo "usage: audit_class6_float_abi.sh ROOT [--allow FILE]" >&2; exit 2; }
ROOT=$1
shift
ALLOW=""
while [ "$#" -gt 0 ]; do
    case "$1" in
        --allow) ALLOW=$2; shift 2 ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
done

tmp_files=$(mktemp)
tmp_allow=$(mktemp)
trap 'rm -f -- "$tmp_files" "$tmp_files.sorted" "$tmp_allow"' EXIT

if [ -n "$ALLOW" ] && [ -f "$ALLOW" ]; then
    cp -- "$ALLOW" "$tmp_allow"
else
    : > "$tmp_allow"
fi

find "$ROOT/code/game/src" -type f \( -name '*.c' -o -name '*.C' \) > "$tmp_files"
find "$ROOT/code/game/include" -type f \( -name '*.h' -o -name '*.H' \) >> "$tmp_files"

LC_ALL=C sort "$tmp_files" > "$tmp_files.sorted"
awk -v root="$ROOT/" -v allow_file="$tmp_allow" -v listfile="$tmp_files.sorted" '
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
function type_cls(decl,    s, n, w) {
    s = decl
    gsub(/(^|[^A-Za-z0-9_])(const|volatile|register|static|inline|extern|signed|unsigned)([^A-Za-z0-9_]|$)/, " ", s)
    if (index(s, "*") > 0 || index(s, "[") > 0 || index(s, "(") > 0) return "PTR"
    gsub(/[^A-Za-z0-9_]+/, " ", s)
    gsub(/^ | $/, "", s)
    n = split(s, w, " ")
    if (n == 0) return "INT"
    if (w[1] == "f32" || w[1] == "float" || (n >= 2 && (w[2] == "f32" || w[2] == "float"))) return "F32"
    if (w[1] == "f64" || w[1] == "double" || (n >= 2 && (w[2] == "f64" || w[2] == "double"))) return "F64"
    return "INT"
}
function sig_of(ret, params,    rc, ps, depth, cur, i, ch, pcls, np, out, unproto, isvar) {
    rc = type_cls(ret)
    gsub(/^[ \t]+|[ \t]+$/, "", params)
    unproto = (params == "")
    isvar = (index(params, "...") > 0)
    if (unproto || params == "void") {
        return rc "|" (unproto ? "U" : "V") "|" (isvar ? "1" : "0") "|"
    }
    depth = 0; cur = ""; out = ""
    for (i = 1; i <= length(params); i++) {
        ch = substr(params, i, 1)
        if (ch == "(" || ch == "[") depth++
        else if (ch == ")" || ch == "]") depth--
        if (ch == "," && depth == 0) {
            pcls = type_cls(cur)
            out = (out == "" ? pcls : out "," pcls)
            cur = ""
        } else {
            cur = cur ch
        }
    }
    gsub(/^[ \t]+|[ \t]+$/, "", cur)
    if (cur != "") {
        pcls = type_cls(cur)
        out = (out == "" ? pcls : out "," pcls)
    }
    return rc "|P|" (isvar ? "1" : "0") "|" out
}
BEGIN {
    while ((getline al < allow_file) > 0) {
        n = split(al, ap, "\t")
        if (n >= 3) {
            if (ap[1] == "path") allow_path[ap[2]] = 1
            else if (ap[1] == "function") allow_fn[ap[2]] = 1
        }
    }
    close(allow_file)
    while ((getline f < listfile) > 0) {
        if (f != "") ARGV[ARGC++] = f
    }
    close(listfile)
}
FNR == 1 {
    in_blk = 0; sp = 0; active = 1
    rel = FILENAME
    if (index(rel, root) == 1) rel = substr(rel, length(root) + 1)
    is_src = (index(rel, "code/game/src/") == 1)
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

    # Function definition on one line (common style in code/game/src): starts at col 0, ends with {
    if (is_src && line ~ /^[A-Za-z_][A-Za-z0-9_ \t\*]*[ \t\*][A-Za-z_][A-Za-z0-9_]*[ \t]*\([^;]*\)[ \t]*\{/) {
        head = line; sub(/\([^;]*\)[ \t]*\{.*$/, "", head)
        if (head !~ /typedef/ && head !~ /=[ \t]*$/) {
            nm = head; sub(/[ \t]+$/, "", nm); sub(/^.*[ \t\*]/, "", nm)
            if (nm != "if" && nm != "while" && nm != "for" && nm != "switch" && nm != "return" && nm != "sizeof") {
                ret = head; sub(nm "[ \t]*$", "", ret)
                params = line; sub(/^[^(]*\(/, "", params); sub(/\)[ \t]*\{.*$/, "", params)
                sg = sig_of(ret, params)
                if (sg ~ /F32|F64/) {
                    if (!(nm in defs)) {
                        defs[nm] = sg
                        def_file[nm] = rel
                        def_line[nm] = FNR
                    }
                }
            }
        }
    }

    # Extern declaration on one line
    if (line ~ /^[ \t]*extern[ \t]+[A-Za-z_][A-Za-z0-9_ \t\*]*[ \t\*][A-Za-z_][A-Za-z0-9_]*[ \t]*\([^;]*\)[ \t]*;/) {
        head = line; sub(/\([^;]*\)[ \t]*;.*$/, "", head)
        nm = head; sub(/[ \t]+$/, "", nm); sub(/^.*[ \t\*]/, "", nm)
        ret = head; sub(nm "[ \t]*$", "", ret)
        params = line; sub(/^[^(]*\(/, "", params); sub(/\)[ \t]*;.*$/, "", params)
        dn++
        decl_nm[dn] = nm
        decl_sig[dn] = sig_of(ret, params)
        decl_file[dn] = rel
        decl_line[dn] = FNR
    }
}
END {
    nd = 0; for (k in defs) nd++
    open_hits = 0; total_hits = 0
    for (i = 1; i <= dn; i++) {
        nm = decl_nm[i]
        if (!(nm in defs)) continue
        split(defs[nm], da, "|")
        split(decl_sig[i], ea, "|")
        note = ""
        if ((da[1] == "F32" || da[1] == "F64" || ea[1] == "F32" || ea[1] == "F64") && da[1] != ea[1]) {
            note = "return " da[1] " declared " ea[1]
        }
        if (ea[2] == "U" || ea[3] == "1") {
            if (da[1] ~ /F32|F64/ || da[4] ~ /F32|F64/) {
                note = (note == "" ? "defined with float, declared unprototyped" : note "; unprototyped")
            }
        } else {
            ndp = split(da[4], dp, ",")
            nep = split(ea[4], ep, ",")
            for (k = 1; k <= ndp; k++) {
                epv = (k <= nep ? ep[k] : "")
                if ((dp[k] == "F32" || dp[k] == "F64" || epv == "F32" || epv == "F64") && dp[k] != epv) {
                    r = "param " k " " dp[k] " declared " epv
                    note = (note == "" ? r : note "; " r)
                }
            }
            if (ndp != nep && da[4] ~ /F32|F64/) {
                r = "arity " ndp " defined, " nep " declared"
                note = (note == "" ? r : note "; " r)
            }
        }
        if (note != "") {
            total_hits++
            allowed = ((nm in allow_fn) || (decl_file[i] in allow_path) || (def_file[nm] in allow_path))
            if (!allowed) open_hits++
            printf "%s\t%s:%d\t%s\t%s\tdefined %s:%d\n", (allowed ? "ALLOWED" : "OPEN"), decl_file[i], decl_line[i], nm, note, def_file[nm], def_line[nm]
        }
    }
    printf "class6 float abi: %d float functions defined, %d mismatches, %d not allowed\n", nd, total_hits, open_hits
    exit (open_hits > 0 ? 1 : 0)
}'
