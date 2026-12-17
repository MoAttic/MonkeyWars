#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verify resident event tables (COMMON/RESIDENT_EVENT_HANDLER.H) across every
# version from source and symbol/alias facts alone.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
GAME="$ROOT/code/game"
HEADER="$GAME/include/COMMON/RESIDENT_EVENT_HANDLER.H"

awk -v game="$GAME" -v header="$HEADER" '
function hex2dec(h,    i, c, v, n) {
    v = 0; h = tolower(h); n = length(h)
    for (i = 1; i <= n; i++) {
        c = substr(h, i, 1)
        v = v * 16 + index("0123456789abcdef", c) - 1
    }
    return v
}
function load_facts(path, addr_map, comm_map,    line, name, hex, rest) {
    delete addr_map
    delete comm_map
    while ((getline line < path) > 0) {
        if (match(line, /^[ \t]*[A-Za-z0-9_]+[ \t]*=[ \t]*0x[0-9A-Fa-f]+;/)) {
            name = line; sub(/^[ \t]*/, "", name); sub(/[ \t]*=.*$/, "", name)
            hex = line; sub(/^.*=[ \t]*0x/, "", hex); sub(/;.*$/, "", hex)
            rest = line; sub(/^[^;]*;/, "", rest)
            addr_map[name] = hex2dec(hex)
            comm_map[name] = rest
        }
    }
    close(path)
}
# Evaluate a VERSION_* #if/#elif expression for macro (any unknown ident -> true).
function eval_cond(expr, macro,    s, tmp, tok, changed, before) {
    sub(/\/\/.*$/, "", expr)
    sub(/\/\*.*$/, "", expr)
    s = expr
    # Replace defined(X) and defined X with X
    while (match(s, /defined[ \t]*\([ \t]*[A-Za-z_][A-Za-z0-9_]*[ \t]*\)/)) {
        tok = substr(s, RSTART, RLENGTH)
        sub(/^defined[ \t]*\([ \t]*/, "", tok)
        sub(/[ \t]*\)$/, "", tok)
        s = substr(s, 1, RSTART - 1) " " tok " " substr(s, RSTART + RLENGTH)
    }
    while (match(s, /defined[ \t]+[A-Za-z_][A-Za-z0-9_]*/)) {
        tok = substr(s, RSTART, RLENGTH)
        sub(/^defined[ \t]+/, "", tok)
        s = substr(s, 1, RSTART - 1) " " tok " " substr(s, RSTART + RLENGTH)
    }
    # Check if any identifier does not start with VERSION_
    tmp = s
    while (match(tmp, /[A-Za-z_][A-Za-z0-9_]*/)) {
        tok = substr(tmp, RSTART, RLENGTH)
        if (substr(tok, 1, 8) != "VERSION_") return 1
        tmp = substr(tmp, RSTART + RLENGTH)
    }
    # Replace VERSION_* with 1 (if == macro) or 0
    while (match(s, /VERSION_[A-Za-z0-9_]*/)) {
        tok = substr(s, RSTART, RLENGTH)
        s = substr(s, 1, RSTART - 1) (tok == macro ? "1" : "0") substr(s, RSTART + RLENGTH)
    }
    gsub(/[ \t]+/, "", s)
    # Reduce boolean expression iteratively
    changed = 1
    while (changed) {
        before = s
        gsub(/!0/, "1", s)
        gsub(/!1/, "0", s)
        gsub(/\(0\)/, "0", s)
        gsub(/\(1\)/, "1", s)
        gsub(/0&&0|0&&1|1&&0/, "0", s)
        gsub(/1&&1/, "1", s)
        gsub(/0\|\|0/, "0", s)
        gsub(/0\|\|1|1\|\|0|1\|\|1/, "1", s)
        changed = (s != before)
    }
    return (s == "1") ? 1 : 0
}
function filter_lines(text, macro, out_arr,    nlines, lines, i, line, depth, plive, blive, taken, live, k, word, rest, val, nout) {
    delete out_arr
    nlines = split(text, lines, "\n")
    depth = 0; nout = 0
    for (i = 1; i <= nlines; i++) {
        line = lines[i]
        live = 1
        for (k = 1; k <= depth; k++) if (!blive[k]) { live = 0; break }
        if (match(line, /^[ \t]*#[ \t]*(if|ifdef|ifndef|elif|else|endif)([^A-Za-z0-9_]|$)/)) {
            word = substr(line, RSTART, RLENGTH)
            sub(/^[ \t]*#[ \t]*/, "", word)
            sub(/[^A-Za-z0-9_].*$/, "", word)
            rest = substr(line, RSTART + length(substr(line, RSTART, RLENGTH)))
            # If the directive ended at a boundary char, put that char back
            if (substr(line, RSTART + RLENGTH - 1, 1) ~ /[^A-Za-z0-9_]/) {
                rest = substr(line, RSTART + RLENGTH - 1)
            }
            sub(/\/\/.*$/, "", rest)
            sub(/\/\*.*$/, "", rest)
            gsub(/^[ \t]+|[ \t]+$/, "", rest)
            if (word == "if" || word == "ifdef" || word == "ifndef") {
                if (word == "if") val = eval_cond(rest, macro)
                else {
                    val = eval_cond("defined(" rest ")", macro)
                    if (word == "ifndef" && substr(rest, 1, 8) == "VERSION_") val = !val
                }
                depth++
                plive[depth] = live
                blive[depth] = val
                taken[depth] = val
            } else if (word == "elif" && depth > 0) {
                val = (!taken[depth]) && eval_cond(rest, macro)
                blive[depth] = val
                if (val) taken[depth] = 1
            } else if (word == "else" && depth > 0) {
                blive[depth] = !taken[depth]
                taken[depth] = 1
            } else if (word == "endif" && depth > 0) {
                depth--
            }
            continue
        }
        if (live) out_arr[++nout] = line
    }
    return nout
}
function join_arr(arr, n,    s, i) {
    s = ""
    for (i = 1; i <= n; i++) s = (i == 1 ? arr[i] : s "\n" arr[i])
    return s
}
BEGIN {
    TAG = "the resident event table: 12-byte rows (event, actor kind, handler)"
    ver[1] = "us-rev1"; mac[1] = "VERSION_US_REV1"
    ver[2] = "us";      mac[2] = "VERSION_US"
    ver[3] = "eu";      mac[3] = "VERSION_EU"
    ver[4] = "eu-x";    mac[4] = "VERSION_EU_X"
    ver[5] = "de";      mac[5] = "VERSION_DE"

    # Unit check on version filter itself
    sample = "#if defined(VERSION_DE)\nde\n#elif defined(VERSION_EU)\neu\n#else\nother\n#endif\n#if !(defined(VERSION_DE) || defined(VERSION_EU_X))\nnot_de\n#endif\n#if FOO\nfoo\n#endif"
    n = filter_lines(sample, "VERSION_DE", fl); if (join_arr(fl, n) != "de\nfoo") { print "filter DE failed" > "/dev/stderr"; exit 1 }
    n = filter_lines(sample, "VERSION_EU", fl); if (join_arr(fl, n) != "eu\nnot_de\nfoo") { print "filter EU failed" > "/dev/stderr"; exit 1 }
    n = filter_lines(sample, "VERSION_US", fl); if (join_arr(fl, n) != "other\nnot_de\nfoo") { print "filter US failed" > "/dev/stderr"; exit 1 }

    # Parse declared tables from RESIDENT_EVENT_HANDLER.H
    ntables = 0
    while ((getline line < header) > 0) {
        if (match(line, /extern ResidentEventHandlerEntry [A-Za-z0-9_]+\[\];/)) {
            t = substr(line, RSTART, RLENGTH)
            sub(/^extern ResidentEventHandlerEntry /, "", t)
            sub(/\[\];$/, "", t)
            declared[t] = 1
            table_list[++ntables] = t
        }
    }
    close(header)
    if (ntables == 0) { print "no tables declared in header" > "/dev/stderr"; exit 1 }

    # Check 1: every alias with TAG matches its row symbol in the same version
    for (v = 1; v <= 5; v++) {
        load_facts(game "/versions/" ver[v] "/symbol_addrs.txt", syms, symc)
        load_facts(game "/versions/" ver[v] "/aliases.txt", als, alc)
        for (name in als) {
            comm = alc[name]
            if (index(comm, TAG) == 0) continue
            if (!(name in declared)) {
                print ver[v] ": aliased table not declared: " name > "/dev/stderr"; exit 1
            }
            if (name in syms) {
                print ver[v] ": table already a symbol: " name > "/dev/stderr"; exit 1
            }
            if (!match(comm, /; [A-Za-z0-9_]+ at \+[0-9]+$/)) {
                print ver[v] ": alias missing row symbol comment: " name > "/dev/stderr"; exit 1
            }
            sub_s = substr(comm, RSTART + 2, RLENGTH - 2)
            split(sub_s, parts, " at +")
            # mawk split treats arg3 as regex so split on spaces instead
            split(sub_s, parts, /[ \t]+/)
            col = parts[1]
            off = substr(parts[3], 2) + 0
            if (off != 0 && off != 4 && off != 8) {
                print ver[v] ": bad offset " off " for " name > "/dev/stderr"; exit 1
            }
            if (!(col in syms)) {
                print ver[v] ": missing column symbol " col " for " name > "/dev/stderr"; exit 1
            }
            if (als[name] != syms[col] - off) {
                print ver[v] ": address mismatch for " name > "/dev/stderr"; exit 1
            }
        }
        # Save known symbols+aliases per version
        for (k in syms) known[v, k] = 1
        for (k in als) known[v, k] = 1
    }

    # Check 2: every table compiled in a version has a symbol or alias in that version
    cmd = "find \"" game "/src\" -name \"*.c\" | sort"
    nusers = 0
    while ((cmd | getline fpath) > 0) {
        txt = ""
        while ((getline line < fpath) > 0) txt = txt line "\n"
        close(fpath)
        hit = 0
        for (i = 1; i <= ntables; i++) {
            t = table_list[i]
            if (index(txt, t) > 0) {
                if (!hit) { nusers++; user_path[nusers] = fpath; user_text[nusers] = txt; hit = 1 }
                user_tables[nusers, t] = 1
            }
        }
    }
    close(cmd)
    if (nusers == 0) { print "no C files reference any resident event table" > "/dev/stderr"; exit 1 }

    for (v = 1; v <= 5; v++) {
        for (u = 1; u <= nusers; u++) {
            n = filter_lines(user_text[u], mac[v], fl)
            body = join_arr(fl, n)
            for (i = 1; i <= ntables; i++) {
                t = table_list[i]
                if (!((u, t) in user_tables)) continue
                if (body ~ ("(^|[^A-Za-z0-9_])" t "([^A-Za-z0-9_]|$)")) {
                    if (!((v, t) in known)) {
                        print ver[v] ": " user_path[u] ": table " t " has no symbol or alias" > "/dev/stderr"
                        exit 1
                    }
                }
            }
        }
    }
    print "event tables: ok (" ntables " tables, " nusers " user files, 5 versions)"
}
'
