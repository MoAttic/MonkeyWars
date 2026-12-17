#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# List data-image byte runs (unsigned char arrays in code/game/src/DATA) that
# game code reads wider than 1 byte whose bytes are not palindromes.
# Usage: tools/mixed_storage_reads.sh [--version us-rev1] [--game PATH]
# Exit 0 if nothing is found, 1 if wide reads of byte storage are found.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
VERSION="us-rev1"
GAME="$ROOT/code/game"

while [ $# -gt 0 ]; do
    case "$1" in
        --version) VERSION="$2"; shift 2 ;;
        --game) GAME="$2"; shift 2 ;;
        *) echo "unknown arg: $1" >&2; exit 2 ;;
    esac
done

MACRO="VERSION_$(printf '%s' "$VERSION" | tr 'a-z-' 'A-Z_')"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/mixed-storage.XXXXXX")
trap 'rm -rf "$TMP"' EXIT

find "$GAME/include" "$GAME/src" -type f \( -name '*.h' -o -name '*.H' -o -name '*.c' -o -name '*.C' \) 2>/dev/null | sort > "$TMP/all_files.txt"
find "$GAME/src/DATA" -type f -name '*.c' 2>/dev/null | sort > "$TMP/data_files.txt"

awk -v game="$GAME" -v ver="$VERSION" -v macro="$MACRO" -v all_list="$TMP/all_files.txt" -v data_list="$TMP/data_files.txt" '
function hex2dec(h,    i, c, v, n) {
    v = 0; h = tolower(h); n = length(h)
    for (i = 1; i <= n; i++) v = v * 16 + index("0123456789abcdef", substr(h, i, 1)) - 1
    return v
}
function eval_cond(expr,    s, tmp, tok, changed, before) {
    sub(/\/\/.*$/, "", expr)
    sub(/\/\*.*$/, "", expr)
    s = expr
    while (match(s, /defined[ \t]*\([ \t]*[A-Za-z_][A-Za-z0-9_]*[ \t]*\)/)) {
        tok = substr(s, RSTART, RLENGTH)
        sub(/^defined[ \t]*\([ \t]*/, "", tok); sub(/[ \t]*\)$/, "", tok)
        s = substr(s, 1, RSTART - 1) " " tok " " substr(s, RSTART + RLENGTH)
    }
    while (match(s, /defined[ \t]+[A-Za-z_][A-Za-z0-9_]*/)) {
        tok = substr(s, RSTART, RLENGTH)
        sub(/^defined[ \t]+/, "", tok)
        s = substr(s, 1, RSTART - 1) " " tok " " substr(s, RSTART + RLENGTH)
    }
    tmp = s
    while (match(tmp, /[A-Za-z_][A-Za-z0-9_]*/)) {
        tok = substr(tmp, RSTART, RLENGTH)
        if (substr(tok, 1, 8) != "VERSION_") return 1
        tmp = substr(tmp, RSTART + RLENGTH)
    }
    while (match(s, /VERSION_[A-Za-z0-9_]*/)) {
        tok = substr(s, RSTART, RLENGTH)
        s = substr(s, 1, RSTART - 1) (tok == macro ? "1" : "0") substr(s, RSTART + RLENGTH)
    }
    gsub(/[ \t]+/, "", s)
    changed = 1
    while (changed) {
        before = s
        gsub(/!0/, "1", s); gsub(/!1/, "0", s)
        gsub(/\(0\)/, "0", s); gsub(/\(1\)/, "1", s)
        gsub(/0&&0|0&&1|1&&0/, "0", s); gsub(/1&&1/, "1", s)
        gsub(/0\|\|0/, "0", s); gsub(/0\|\|1|1\|\|0|1\|\|1/, "1", s)
        changed = (s != before)
    }
    return (s == "1") ? 1 : 0
}
function read_active(path, out_lines,    line, depth, blive, taken, live, k, word, rest, val, n) {
    delete out_lines
    depth = 0; n = 0
    while ((getline line < path) > 0) {
        n++
        if (match(line, /^[ \t]*#[ \t]*(if|ifdef|ifndef|elif|else|endif)([^A-Za-z0-9_]|$)/)) {
            word = substr(line, RSTART, RLENGTH)
            sub(/^[ \t]*#[ \t]*/, "", word)
            sub(/[^A-Za-z0-9_].*$/, "", word)
            rest = substr(line, RSTART + RLENGTH)
            if (substr(line, RSTART + RLENGTH - 1, 1) ~ /[^A-Za-z0-9_]/)
                rest = substr(line, RSTART + RLENGTH - 1)
            sub(/\/\/.*$/, "", rest); sub(/\/\*.*$/, "", rest)
            gsub(/^[ \t]+|[ \t]+$/, "", rest)
            if (word == "if" || word == "ifdef" || word == "ifndef") {
                if (word == "if") val = eval_cond(rest)
                else {
                    val = eval_cond("defined(" rest ")")
                    if (word == "ifndef" && substr(rest, 1, 8) == "VERSION_") val = !val
                }
                depth++; blive[depth] = val; taken[depth] = val
            } else if (word == "elif" && depth > 0) {
                val = (!taken[depth]) && eval_cond(rest)
                blive[depth] = val; if (val) taken[depth] = 1
            } else if (word == "else" && depth > 0) {
                blive[depth] = !taken[depth]; taken[depth] = 1
            } else if (word == "endif" && depth > 0) {
                depth--
            }
            out_lines[n] = ""
            continue
        }
        live = 1
        for (k = 1; k <= depth; k++) if (!blive[k]) { live = 0; break }
        out_lines[n] = live ? line : ""
    }
    close(path)
    return n
}
function ord(c) {
    return ascii[c]
}
# Parse byte array initializer ("text" or { 0x.., .. }) into byte_out[0..count-1].
# Returns 1 if parsed, 0 if unknown.
function parse_bytes(init, count, byte_out,    s, i, n, idx, ch, esc, tok, val) {
    delete byte_out
    for (i = 0; i < count; i++) byte_out[i] = 0
    s = init
    gsub(/^[ \t\r\n]+|[ \t\r\n]+$/, "", s)
    if (substr(s, 1, 1) == "\"") {
        n = length(s)
        idx = 0
        for (i = 2; i < n && idx < count; i++) {
            ch = substr(s, i, 1)
            if (ch == "\\") {
                i++
                esc = substr(s, i, 1)
                if (esc == "n") byte_out[idx++] = 10
                else if (esc == "r") byte_out[idx++] = 13
                else if (esc == "t") byte_out[idx++] = 9
                else if (esc == "0") byte_out[idx++] = 0
                else if (esc == "x") { byte_out[idx++] = hex2dec(substr(s, i + 1, 2)); i += 2 }
                else byte_out[idx++] = ord(esc)
            } else {
                byte_out[idx++] = ord(ch)
            }
        }
        return 1
    }
    idx = 0
    while (match(s, /0[xX][0-9A-Fa-f]+|[0-9]+|\x27(\\.|[^\x27])\x27|"(\\.|[^"])*"/)) {
        tok = substr(s, RSTART, RLENGTH)
        s = substr(s, RSTART + RLENGTH)
        if (substr(tok, 1, 1) == "\"") return 0
        if (idx >= count) break
        if (substr(tok, 1, 1) == "\x27") {
            ch = substr(tok, 2, length(tok) - 2)
            if (substr(ch, 1, 1) == "\\") {
                esc = substr(ch, 2, 1)
                if (esc == "n") val = 10
                else if (esc == "r") val = 13
                else if (esc == "t") val = 9
                else if (esc == "0") val = 0
                else val = ord(esc)
            } else val = ord(ch)
            byte_out[idx++] = val
        } else if (substr(tok, 1, 2) == "0x" || substr(tok, 1, 2) == "0X") {
            byte_out[idx++] = hex2dec(substr(tok, 3)) % 256
        } else {
            byte_out[idx++] = (tok + 0) % 256
        }
    }
    return 1
}
function split_groups(body, out_g,    i, n, ch, prev, depth, quote, cur, ng) {
    delete out_g
    depth = 0; quote = 0; cur = ""; ng = 0; prev = ""
    n = length(body)
    for (i = 1; i <= n; i++) {
        ch = substr(body, i, 1)
        if (quote) {
            cur = cur ch
            if (ch == "\"" && prev != "\\") {
                quote = 0
                if (depth == 0) out_g[++ng] = cur
            }
            prev = ch
            continue
        }
        if (ch == "\"") {
            quote = 1
            cur = (depth ? cur : "") ch
        } else if (ch == "{") {
            depth++
            cur = (depth == 1) ? "" : cur ch
        } else if (ch == "}") {
            depth--
            if (depth == 0) out_g[++ng] = cur
            else cur = cur ch
        } else if (depth > 0) {
            cur = cur ch
        }
        prev = ch
    }
    return ng
}
BEGIN {
    for (i = 0; i < 256; i++) ascii[sprintf("%c", i)] = i

    W["unsigned char"] = 1; W["signed char"] = 1; W["char"] = 1; W["u8"] = 1; W["s8"] = 1
    W["unsigned short"] = 2; W["signed short"] = 2; W["short"] = 2; W["u16"] = 2; W["s16"] = 2
    W["unsigned int"] = 4; W["signed int"] = 4; W["int"] = 4; W["float"] = 4; W["u32"] = 4; W["s32"] = 4; W["f32"] = 4
    W["unsigned long long"] = 8; W["long long"] = 8; W["double"] = 8; W["u64"] = 8; W["s64"] = 8; W["f64"] = 8

    TRE = "(unsigned char|signed char|unsigned short|signed short|unsigned int|signed int|unsigned long long|long long|char|short|int|float|double|u8|s8|u16|s16|u32|s32|u64|s64|f32|f64)"

    # 1. Load symbols and aliases for version
    nsym = 0
    for (fidx = 1; fidx <= 2; fidx++) {
        spath = game "/versions/" ver "/" (fidx == 1 ? "symbol_addrs.txt" : "aliases.txt")
        while ((getline line < spath) > 0) {
            if (match(line, /^[ \t]*[A-Za-z0-9_]+[ \t]*=[ \t]*0x[0-9A-Fa-f]+[ \t]*;/)) {
                nm = line; sub(/^[ \t]*/, "", nm); sub(/[ \t]*=.*$/, "", nm)
                hx = line; sub(/^.*=[ \t]*0x/, "", hx); sub(/[ \t]*;.*$/, "", hx)
                if (!(nm in addr)) {
                    addr[nm] = hex2dec(hx)
                    sym_list[++nsym] = nm
                }
            }
        }
        close(spath)
    }

    # 2. Load extern declarations across include/ and src/
    ext_re = "(^|[^A-Za-z0-9_])extern[ \t]+(const[ \t]+)?(volatile[ \t]+)?" TRE "[ \t]+[A-Za-z_][A-Za-z0-9_]*([ \t]*\\[[ \t]*[0-9]*[ \t]*\\])?"
    while ((getline fpath < all_list) > 0) {
        nlines = read_active(fpath, fl)
        for (i = 1; i <= nlines; i++) {
            s = fl[i]
            if (index(s, "extern") == 0) continue
            while (match(s, ext_re)) {
                m = substr(s, RSTART, RLENGTH)
                s = substr(s, RSTART + RLENGTH)
                sub(/^[^A-Za-z0-9_]*extern[ \t]+(const[ \t]+)?(volatile[ \t]+)?/, "", m)
                match(m, "^" TRE)
                typ = substr(m, RSTART, RLENGTH)
                rest = substr(m, RSTART + RLENGTH)
                sub(/^[ \t]+/, "", rest)
                match(rest, /^[A-Za-z_][A-Za-z0-9_]*/)
                nm = substr(rest, RSTART, RLENGTH)
                arr = substr(rest, RSTART + RLENGTH)
                cnt = 1
                if (match(arr, /[0-9]+/)) cnt = substr(arr, RSTART, RLENGTH) + 0
                if (!(nm in decl_typ)) {
                    decl_typ[nm] = typ
                    decl_cnt[nm] = cnt
                }
            }
        }
    }
    close(all_list)

    # 3. Scan DATA/*.c for unsigned char runs
    mem_re = "^[ \t]*" TRE "[ \t]+[A-Za-z_][A-Za-z0-9_]*[ \t]*\\[[ \t]*[0-9]+[ \t]*\\][ \t]*;"
    lone_re = "^(static[ \t]+)?(const[ \t]+)?" TRE "[ \t]+[A-Za-z_][A-Za-z0-9_]*[ \t]*\\[[ \t]*[0-9]+[ \t]*\\][ \t]*="
    nruns = 0
    while ((getline fpath < data_list) > 0) {
        nlines = read_active(fpath, fl)
        in_struct = 0; nmemb = 0
        for (i = 1; i <= nlines; i++) {
            line = fl[i]
            if (line ~ /^(struct|static struct|const struct) \{/) {
                in_struct = 1; nmemb = 0
                continue
            }
            if (in_struct) {
                if (match(line, mem_re)) {
                    s = line; sub(/^[ \t]*/, "", s)
                    match(s, "^" TRE)
                    mt = substr(s, RSTART, RLENGTH)
                    rest = substr(s, RSTART + RLENGTH); sub(/^[ \t]+/, "", rest)
                    match(rest, /^[A-Za-z_][A-Za-z0-9_]*/)
                    mn = substr(rest, RSTART, RLENGTH)
                    match(rest, /\[[ \t]*[0-9]+/)
                    mc = substr(rest, RSTART + 1, RLENGTH - 1) + 0
                    nmemb++
                    m_typ[nmemb] = mt; m_name[nmemb] = mn; m_cnt[nmemb] = mc
                    continue
                }
                if (match(line, /^\}[ \t]*[A-Za-z_][A-Za-z0-9_]*([ \t]*\[[^\]]*\])?[ \t]*=/)) {
                    in_struct = 0
                    snm = substr(line, RSTART, RLENGTH)
                    sub(/^\}[ \t]*/, "", snm); sub(/[^A-Za-z0-9_].*$/, "", snm)
                    if (snm in addr) {
                        base = addr[snm]
                        # Collect initializer through ;
                        init_txt = line; sub(/^[^=]*=/, "", init_txt)
                        j = i
                        while (init_txt !~ /;[ \t]*$/ && j < nlines) { j++; init_txt = init_txt "\n" fl[j] }
                        sub(/;[ \t]*$/, "", init_txt)
                        gsub(/^[ \t\r\n]+|[ \t\r\n]+$/, "", init_txt)
                        if (substr(init_txt, 1, 1) == "{" && substr(init_txt, length(init_txt), 1) == "}")
                            init_txt = substr(init_txt, 2, length(init_txt) - 2)
                        ng = split_groups(init_txt, grps)
                        off = 0
                        for (k = 1; k <= nmemb; k++) {
                            mw = W[m_typ[k]]
                            off = int((off + mw - 1) / mw) * mw
                            if (mw == 1) {
                                nruns++
                                r_unit[nruns] = fpath
                                r_sym[nruns] = snm
                                r_mem[nruns] = m_name[k]
                                r_lo[nruns] = base + off
                                r_hi[nruns] = base + off + m_cnt[k]
                                gtxt = (k <= ng) ? grps[k] : ""
                                ok = parse_bytes(gtxt, m_cnt[k], bv)
                                for (bi = 0; bi < m_cnt[k]; bi++)
                                    image[base + off + bi] = ok ? bv[bi] : -1
                            }
                            off += mw * m_cnt[k]
                        }
                    }
                    continue
                }
                continue
            }
            if (match(line, lone_re)) {
                s = line; sub(/^(static[ \t]+)?(const[ \t]+)?/, "", s)
                match(s, "^" TRE)
                lt = substr(s, RSTART, RLENGTH)
                if (W[lt] == 1) {
                    rest = substr(s, RSTART + RLENGTH); sub(/^[ \t]+/, "", rest)
                    match(rest, /^[A-Za-z_][A-Za-z0-9_]*/)
                    ln = substr(rest, RSTART, RLENGTH)
                    match(rest, /\[[ \t]*[0-9]+/)
                    lc = substr(rest, RSTART + 1, RLENGTH - 1) + 0
                    if (ln in addr) {
                        lo = addr[ln]
                        init_txt = line; sub(/^[^=]*=/, "", init_txt)
                        j = i
                        while (init_txt !~ /;[ \t]*$/ && j < nlines) { j++; init_txt = init_txt "\n" fl[j] }
                        sub(/;[ \t]*$/, "", init_txt)
                        nruns++
                        r_unit[nruns] = fpath
                        r_sym[nruns] = ln
                        r_mem[nruns] = ""
                        r_lo[nruns] = lo
                        r_hi[nruns] = lo + lc
                        ok = parse_bytes(init_txt, lc, bv)
                        for (bi = 0; bi < lc; bi++)
                            image[lo + bi] = ok ? bv[bi] : -1
                    }
                }
            }
        }
    }
    close(data_list)

    # 4. Find wider extern symbols overlapping byte runs with non-palindrome bytes
    found = 0
    for (r = 1; r <= nruns; r++) {
        lo = r_lo[r]; hi = r_hi[r]
        for (si = 1; si <= nsym; si++) {
            nm = sym_list[si]
            if (nm == r_sym[r] || !(nm in decl_typ)) continue
            w = W[decl_typ[nm]]
            if (w <= 1) continue
            cnt = decl_cnt[nm]
            a = addr[nm]
            if (!(a < hi && a + w * cnt > lo)) continue
            first = int((lo - a + w - 1) / w); if (first < 0) first = 0
            last = int((hi - a + w - 1) / w); if (last > cnt) last = cnt
            first_diff = -1
            for (e = first; e < last; e++) {
                elo = a + w * e
                if (elo < lo && elo + w > lo) continue
                pal = 1
                for (bi = 0; bi < w; bi++) {
                    if (!((elo + bi) in image) || image[elo + bi] < 0) { pal = 0; break }
                    if (image[elo + bi] != image[elo + w - 1 - bi]) { pal = 0; break }
                }
                if (!pal) { first_diff = e; break }
            }
            if (first_diff < 0) continue
            found++
            mem = (r_mem[r] != "") ? "." r_mem[r] : ""
            el = (cnt > 1) ? "[" first_diff "..]" : ""
            printf "%08x %s%s (%s x%d) in %s%s+0x%x [%s]\n", a, nm, el, decl_typ[nm], cnt, r_sym[r], mem, (a + w * first_diff - lo), r_unit[r]
        }
    }
    printf "%d wide read(s) of byte storage\n", found
    exit (found > 0 ? 1 : 0)
}
'
