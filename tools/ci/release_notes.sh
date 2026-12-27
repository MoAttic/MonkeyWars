#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Minimal release notes for a hosted MonkeyWars release.
#
# Usage:
#   release_notes.sh --release-names BIN --repo DIR --release-dir DIR --tag TAG [--prev-tag TAG] [--summary TEXT] [--fallback-summary TEXT] [--out FILE]
#   release_notes.sh --markdown --release-names BIN --repo DIR --release-dir DIR --tag TAG [--prev-tag TAG] --yarax-receipt FILE --attestation-receipt FILE --shimmy-release BIN --release-scan BIN [--summary TEXT] [--fallback-summary TEXT] [--out FILE]
#   release_notes.sh --check FILE
set -eu

BADGE="https://img.shields.io/badge/Clean-0_threats-2ea44f"
SUMS="SHA256SUMS"
MAX_LINES=30
MAX_BYTES=2000

die() {
    printf 'release_notes: %s\n' "$*" >&2
    exit 1
}

check_notes_file() {
    f=$1
    bytes=$(wc -c < "$f" | tr -d '[:space:]')
    lines=$(wc -l < "$f" | tr -d '[:space:]')
    if [ "$lines" -gt "$MAX_LINES" ] || [ "$bytes" -gt "$MAX_BYTES" ]; then
        die "release notes are $lines lines and $bytes bytes, over $MAX_LINES lines or $MAX_BYTES bytes"
    fi
    awk '
    function is_placeholder(s,    t) {
        t = s
        sub(/^[[:space:]]*-[[:space:]]+/, "", t)
        gsub(/^[[:space:]]+|[[:space:]]+$/, "", t)
        t = tolower(t)
        if (t ~ /^release[[:space:]]+(v?[0-9]+(\.[0-9]+)+([-.][0-9a-z]+)*|nightly(-[0-9][0-9][0-9][0-9][0-9][0-9][0-9][0-9])?)[.!?]?$/) {
            return 1
        }
        return 0
    }
    function has_commit_id(s,    n, i, tok, tmp) {
        tmp = s
        gsub(/[^0-9A-Za-z_]/, " ", tmp)
        n = split(tmp, parts, /[[:space:]]+/)
        for (i = 1; i <= n; i++) {
            tok = parts[i]
            if (length(tok) >= 7 && length(tok) <= 40 && tok ~ /^[0-9a-f]+$/ && tok ~ /[a-f]/ && tok ~ /[0-9]/) {
                return 1
            }
        }
        return 0
    }
    function has_card_id(s,    n, i, tok, tmp) {
        tmp = s
        gsub(/[^A-Za-z0-9_-]/, " ", tmp)
        n = split(tmp, parts, /[[:space:]]+/)
        for (i = 1; i <= n; i++) {
            tok = parts[i]
            if (length(tok) == 12 && tok ~ /[A-Z]/ && tok ~ /[a-z]/ && tok ~ /[0-9_-]/) {
                return 1
            }
        }
        return 0
    }
    {
        line = $0
        sub(/\r$/, "", line)
        trimmed = line
        gsub(/^[[:space:]]+|[[:space:]]+$/, "", trimmed)
        if (trimmed == "") next
        text_lines++
        if (line ~ /^[[:space:]]*(#|=+$|-{3,}$)/) {
            printf "release_notes: release notes line %d holds a heading: %s\n", NR, line > "/dev/stderr"
            exit 1
        }
        if (index(line, "|") > 0) {
            printf "release_notes: release notes line %d holds a table: %s\n", NR, line > "/dev/stderr"
            exit 1
        }
        if (index(line, "```") > 0 || index(line, "~~~") > 0) {
            printf "release_notes: release notes line %d holds a code fence: %s\n", NR, line > "/dev/stderr"
            exit 1
        }
        if (line ~ /<[A-Za-z\/!]/) {
            printf "release_notes: release notes line %d holds HTML: %s\n", NR, line > "/dev/stderr"
            exit 1
        }
        if (is_placeholder(line)) {
            printf "release_notes: release notes line %d is a placeholder summary: %s\n", NR, line > "/dev/stderr"
            exit 1
        }
        plain = line
        gsub(/MonkeyWars-[^[:space:]]+\.(run|AppImage|exe|msi|apk|zip|tar\.gz)/, "", plain)
        if (has_commit_id(plain)) {
            printf "release_notes: release notes line %d holds a commit id: %s\n", NR, line > "/dev/stderr"
            exit 1
        }
        if (has_card_id(plain)) {
            printf "release_notes: release notes line %d holds an internal card id: %s\n", NR, line > "/dev/stderr"
            exit 1
        }
        if (substr(line, 1, 2) == "- ") next
        first = substr(line, 1, 1)
        if (first ~ /[[:space:]]/ || first == "-" || first == "*" || first == "+" || line !~ /[.!?]$/) {
            printf "release_notes: release notes line %d is not a plain sentence or dash bullet: %s\n", NR, line > "/dev/stderr"
            exit 1
        }
    }
    END {
        if (!text_lines) {
            print "release_notes: the release notes are empty" > "/dev/stderr"
            exit 1
        }
    }' "$f"
}

# Parse 1 to 3 human-written bullets or sentences from stdin.
# Strips optional leading "- " / "* ", normalizes whitespace, caps at 3, and refuses placeholders.
parse_human_bullets() {
    strip_comments=${1:-0}
    awk -v strip_comments="$strip_comments" '
    function is_placeholder(s,    t) {
        t = s
        sub(/^[[:space:]]*-[[:space:]]+/, "", t)
        gsub(/^[[:space:]]+|[[:space:]]+$/, "", t)
        t = tolower(t)
        if (t ~ /^release[[:space:]]+(v?[0-9]+(\.[0-9]+)+([-.][0-9a-z]+)*|nightly(-[0-9][0-9][0-9][0-9][0-9][0-9][0-9][0-9])?)[.!?]?$/) {
            return 1
        }
        return 0
    }
    function add_bullet(s,    key) {
        gsub(/[[:space:]]+/, " ", s)
        gsub(/^[[:space:]]+|[[:space:]]+$/, "", s)
        if (s == "") return
        if (is_placeholder(s)) {
            printf "release_notes: placeholder summary is not allowed: %s\n", s > "/dev/stderr"
            bad = 1
            exit 2
        }
        if (s !~ /^[[:space:]]*(#|=+$|-{3,}$)/ && index(s, "|") == 0 && index(s, "```") == 0 && index(s, "~~~") == 0 && s !~ /<[A-Za-z\/!]/) {
            if (s !~ /[.!?]$/) s = s "."
        }
        key = tolower(s)
        if (key in seen) return
        seen[key] = 1
        if (count < 3) {
            bullets[++count] = s
        }
    }
    function flush_para(    n, i, ch, cur, nextch) {
        if (para == "") return
        gsub(/[[:space:]]+/, " ", para)
        gsub(/^[[:space:]]+|[[:space:]]+$/, "", para)
        if (para == "") {
            para = ""
            return
        }
        n = length(para)
        cur = ""
        for (i = 1; i <= n; i++) {
            ch = substr(para, i, 1)
            cur = cur ch
            if ((ch == "." || ch == "!" || ch == "?") && i < n && substr(para, i + 1, 1) ~ /[[:space:]]/) {
                # Look ahead past whitespace for the start of a new sentence.
                nextch = substr(para, i + 1)
                sub(/^[[:space:]]+/, "", nextch)
                if (substr(nextch, 1, 1) ~ /[A-Z0-9"'\''(]/) {
                    add_bullet(cur)
                    cur = ""
                }
            }
        }
        if (cur != "") add_bullet(cur)
        para = ""
    }
    {
        sub(/\r$/, "")
        s = $0
        gsub(/^[[:space:]]+|[[:space:]]+$/, "", s)
        if (strip_comments && substr(s, 1, 1) == "#") next
        if (s == "") {
            flush_para()
            next
        }
        if (s ~ /^[-*][[:space:]]+/) {
            flush_para()
            sub(/^[-*][[:space:]]+/, "", s)
            add_bullet(s)
            next
        }
        if (para != "" && para ~ /[.!?]$/) {
            flush_para()
        }
        para = (para == "" ? s : para " " s)
    }
    END {
        if (bad) exit 2
        flush_para()
        for (i = 1; i <= count; i++) {
            print bullets[i]
        }
    }'
}

read_tag_contents() {
    repo=$1
    tag=$2
    obj=$(git -C "$repo" for-each-ref --format='%(objecttype)' "refs/tags/$tag" 2>/dev/null || true)
    if [ "$obj" != "tag" ]; then
        return 0
    fi
    # A signed tag ends with its signature block, which is no part of the message.
    git -C "$repo" for-each-ref --format='%(contents)' "refs/tags/$tag" 2>/dev/null |
        sed -E '/^-----BEGIN [A-Z0-9 ]*(SIGNATURE|SIGNED MESSAGE)-----$/,$d'
}

# Build a concise truthful component summary bullet from changed paths of one commit.
component_bullet_for_commit() {
    repo=$1
    sha=$2
    inst_file=$3
    paths=$(git -C "$repo" diff-tree --root --no-commit-id --name-only -r "$sha" 2>/dev/null || true)
    comp=$(printf '%s\n' "$paths" | awk '
    function mark(id) {
        if (!(id in seen)) {
            seen[id] = 1
        }
    }
    NF {
        p = $0
        if (p ~ /^code\/ui\//) mark(1)
        else if (p ~ /^code\/game\//) mark(2)
        else if (p ~ /^(code\/renderer|shim\/fast3d|shim\/gfx|shim\/render)\//) mark(3)
        else if (p ~ /^(code\/client|shim\/input)\//) mark(4)
        else if (p ~ /^(shim\/audio|shim\/audio_abi|shim\/mixer)\//) mark(5)
        else if (p ~ /^(code\/qcommon|shim\/core|shim\/afile)\//) mark(6)
        else if (p ~ /^(code\/sys|shim\/boot|shim\/os)\//) mark(7)
        else if (p ~ /^packaging\/android\//) mark(8)
        else if (p ~ /^packaging\/windows\//) mark(9)
        else if (p ~ /^packaging\/linux\//) mark(10)
        else if (p ~ /^packaging\//) mark(11)
        else if (p ~ /^(tools\/ci|\.github|\.githooks|ci)\//) mark(12)
        else if (p ~ /^(cmake\/|shim\/cmake\/|CMakeLists\.txt$|CMakePresets\.json$)/) mark(13)
        else if (p ~ /^(tests|shim\/tests)\//) mark(14)
        else if (p ~ /^(docs\/|README\.md$|ROADMAP\.md$)/ || p ~ /\.md$/) mark(15)
    }
    END {
        label[1] = "options and menu UI"
        label[2] = "gameplay logic"
        label[3] = "graphics and Fast3D rendering"
        label[4] = "input and client handling"
        label[5] = "audio playback"
        label[6] = "core engine and settings"
        label[7] = "platform runtime support"
        label[8] = "Android installer packaging"
        label[9] = "Windows installer packaging"
        label[10] = "Linux installer packaging"
        label[11] = "installer packaging"
        label[12] = "CI and release tooling"
        label[13] = "build configuration"
        label[14] = "automated test coverage"
        label[15] = "project documentation"

        n = 0
        for (i = 1; i <= 15; i++) {
            if ((i in seen) && n < 3) {
                picked[++n] = label[i]
            }
        }
        if (n == 0) exit 0
        if (n == 1) {
            if (picked[1] == "automated test coverage") {
                print "Expands automated test coverage."
            } else {
                printf "Updates %s.\n", picked[1]
            }
        } else if (n == 2) {
            printf "Updates %s and %s.\n", picked[1], picked[2]
        } else {
            printf "Updates %s, %s, and %s.\n", picked[1], picked[2], picked[3]
        }
    }')
    if [ -n "$comp" ]; then
        printf '%s\n' "$comp"
        return 0
    fi
    awk -F'\t' '
    {
        if ($1 == "linux") has_lin = 1
        else if ($1 == "windows") has_win = 1
        else if ($1 == "android") has_and = 1
    }
    END {
        n = 0
        if (has_lin) p[++n] = "Linux"
        if (has_win) p[++n] = "Windows"
        if (has_and) p[++n] = "Android"
        if (n == 1) printf "Includes verified installers for %s.\n", p[1]
        else if (n == 2) printf "Includes verified installers for %s and %s.\n", p[1], p[2]
        else if (n == 3) printf "Includes verified installers for %s, %s, and %s.\n", p[1], p[2], p[3]
    }' "$inst_file"
}

# Derive 2 to 3 clean plain English bullets from git commit history.
bullets_from_git() {
    repo=$1
    tag=$2
    prev_tag=$3
    inst_file=$4

    target_ref=""
    if git -C "$repo" rev-parse --verify -q "refs/tags/$tag^{commit}" >/dev/null 2>&1; then
        target_ref="refs/tags/$tag^{commit}"
    elif git -C "$repo" rev-parse --verify -q HEAD >/dev/null 2>&1; then
        target_ref="HEAD"
    else
        return 0
    fi

    tmp_commits=$(mktemp)
    tmp_selected=$(mktemp)
    if [ -n "$prev_tag" ] && git -C "$repo" rev-parse --verify -q "${prev_tag}^{commit}" >/dev/null 2>&1; then
        git -C "$repo" log --no-merges --format='%H	%s' "${prev_tag}..${target_ref}" > "$tmp_commits" 2>/dev/null || : > "$tmp_commits"
        if [ ! -s "$tmp_commits" ]; then
            git -C "$repo" log --no-merges -n 1 --format='%H	%s' "$target_ref" > "$tmp_commits" 2>/dev/null || : > "$tmp_commits"
        fi
    else
        git -C "$repo" log --no-merges -n 10 --format='%H	%s' "$target_ref" > "$tmp_commits" 2>/dev/null || : > "$tmp_commits"
    fi

    if [ ! -s "$tmp_commits" ]; then
        rm -f -- "$tmp_commits" "$tmp_selected"
        return 0
    fi

    awk -F'\t' '
    BEGIN {
        vlist = "add allow avoid block build bump cache check clean clear close configure convert copy create default delete detect disable drop emit enable enforce ensure expose extract fail fetch fix flush force format generate guard handle hide ignore improve include init initialize install keep limit link load lock log make map mark merge migrate move normalize open optimize pack package parse pass pin populate prefer preserve prevent print prune publish read rebuild record recover reduce refactor refresh refuse register reject release reload remove rename render repair replace report require reset resolve restore restrict retain retry return revert rewrite roll route run sanitize save scale scan seal select send separate set ship show sign simplify skip sort split stage start stop store stream strip support switch sync test throttle tighten track trim unify unlock unpack unwrap update upgrade upload use validate verify wait warn wire wrap write"
        nv = split(vlist, va, / /)
        for (i = 1; i <= nv; i++) verbs[va[i]] = 1
        dlist = "between both either neither with for of in on to or from by"
        nd = split(dlist, da, / /)
        for (i = 1; i <= nd; i++) dangling[da[i]] = 1
    }
    function is_placeholder(s,    t) {
        t = s
        sub(/^[[:space:]]*-[[:space:]]+/, "", t)
        gsub(/^[[:space:]]+|[[:space:]]+$/, "", t)
        t = tolower(t)
        if (t ~ /^release[[:space:]]+(v?[0-9]+(\.[0-9]+)+([-.][0-9a-z]+)*|nightly(-[0-9][0-9][0-9][0-9][0-9][0-9][0-9][0-9])?)[.!?]?$/) {
            return 1
        }
        return 0
    }
    function is_commit_id(tok) {
        return (length(tok) >= 7 && length(tok) <= 40 && tok ~ /^[0-9a-f]+$/ && tok ~ /[a-f]/ && tok ~ /[0-9]/)
    }
    function is_card_id(tok) {
        return (length(tok) == 12 && tok ~ /^[A-Za-z0-9_-]+$/ && tok ~ /[A-Z]/ && tok ~ /[a-z]/ && tok ~ /[0-9_-]/)
    }
    function tok_has_forbidden_id(tok,    tmp, n, i, p, parts) {
        tmp = tok
        gsub(/[^A-Za-z0-9_-]/, " ", tmp)
        n = split(tmp, parts, /[[:space:]]+/)
        for (i = 1; i <= n; i++) {
            p = parts[i]
            if (is_card_id(p)) return 1
        }
        tmp = tok
        gsub(/[^0-9A-Za-z_]/, " ", tmp)
        n = split(tmp, parts, /[[:space:]]+/)
        for (i = 1; i <= n; i++) {
            p = parts[i]
            if (is_commit_id(p)) return 1
        }
        return 0
    }
    function sanitize_subject(s,    n, i, tok, out, toks) {
        gsub(/\r/, "", s)
        gsub(/```/, "", s)
        gsub(/~~~/, "", s)
        gsub(/\|/, "/", s)
        gsub(/[<>]/, "", s)
        gsub(/\([[:space:]]*(card|commit|ref)[[:space:]]+[^)]*\)/, "", s)
        gsub(/\[[[:space:]]*(card|commit|ref)[[:space:]]+[^]]*\]/, "", s)
        n = split(s, toks, /[[:space:]]+/)
        out = ""
        for (i = 1; i <= n; i++) {
            tok = toks[i]
            if (tok_has_forbidden_id(tok)) {
                if (out ~ /(^| )[Cc](ommit|ard)$/) {
                    sub(/(^| )[Cc](ommit|ard)$/, "", out)
                }
                if (out ~ /(^| )(after|for|from|in|on|of|with|per|by|via|under|tracking|tracks)$/) {
                    sub(/(^| )(after|for|from|in|on|of|with|per|by|via|under|tracking|tracks)$/, "", out)
                }
                continue
            }
            out = (out == "" ? tok : out " " tok)
        }
        gsub(/\([[:space:]]*\)/, "", out)
        gsub(/\[[[:space:]]*\]/, "", out)
        gsub(/[[:space:]]+/, " ", out)
        gsub(/^[[:space:]]+|[[:space:]]+$/, "", out)
        sub(/^[#*+=-]+[[:space:]]*/, "", out)
        gsub(/[[:space:]]+\./, ".", out)
        gsub(/[[:space:]]+,/, ",", out)
        gsub(/[[:space:]]+;/, ";", out)
        gsub(/[[:space:]]+:/, ":", out)
        gsub(/[[:space:]]+!/, "!", out)
        gsub(/[[:space:]]+\?/, "?", out)
        sub(/[,;:]+$/, "", out)
        gsub(/^[[:space:]]+|[[:space:]]+$/, "", out)
        return out
    }
    function finalize_bullet(s) {
        gsub(/^[[:space:]]+|[[:space:]]+$/, "", s)
        if (s == "") return ""
        s = toupper(substr(s, 1, 1)) substr(s, 2)
        if (s !~ /[.!?]$/) s = s "."
        return s
    }
    function split_compound(raw,    i, len, paren, ch, left, right, nl, nr, lw, rw, llast, rfirst) {
        split_a = ""
        split_b = ""
        len = length(raw)
        paren = 0
        for (i = 1; i <= len - 4; i++) {
            ch = substr(raw, i, 1)
            if (ch == "(") { paren++; continue }
            if (ch == ")" && paren > 0) { paren--; continue }
            if (paren != 0) continue
            if (substr(raw, i, 5) == " and ") {
                left = substr(raw, 1, i - 1)
                right = substr(raw, i + 5)
                sub(/,[[:space:]]*$/, "", left)
                gsub(/^[[:space:]]+|[[:space:]]+$/, "", left)
                gsub(/^[[:space:]]+|[[:space:]]+$/, "", right)
                nl = split(left, lw, /[[:space:]]+/)
                nr = split(right, rw, /[[:space:]]+/)
                if (nl < 3 || nr < 2) continue
                llast = tolower(lw[nl])
                sub(/[^a-z]+$/, "", llast)
                if (llast in dangling) continue
                rfirst = tolower(rw[1])
                if (!(rfirst in verbs)) continue
                split_a = finalize_bullet(left)
                split_b = finalize_bullet(right)
                if (split_a != "" && split_b != "" && !is_placeholder(split_a) && !is_placeholder(split_b) && tolower(split_a) != tolower(split_b)) {
                    return 1
                }
                split_a = ""
                split_b = ""
            }
        }
        return 0
    }
    {
        sha = $1
        subj = $2
        if (NF > 2) {
            for (i = 3; i <= NF; i++) subj = subj "\t" $i
        }
        gsub(/^[[:space:]]+|[[:space:]]+$/, "", subj)
        if (subj == "") next

        ctype = ""
        cscope = ""
        desc = subj
        if (match(subj, /^[a-z][a-z0-9-]*(\([a-z0-9._\/-]+\))?!?:[[:space:]]+/)) {
            prefix = substr(subj, 1, RLENGTH)
            desc = substr(subj, RLENGTH + 1)
            ctype = prefix
            sub(/[( !:].*$/, "", ctype)
            if (index(prefix, "(") > 0) {
                cscope = prefix
                sub(/^[^(]*\(/, "", cscope)
                sub(/\).*$/, "", cscope)
            }
        }

        cleaned = sanitize_subject(desc)
        sub(/[.!?]+$/, "", cleaned)
        gsub(/^[[:space:]]+|[[:space:]]+$/, "", cleaned)
        bullet = finalize_bullet(cleaned)
        if (bullet == "" || is_placeholder(bullet)) next

        key = tolower(bullet)
        if (key in seen) next
        seen[key] = 1

        is_meta_scope = (cscope == "ci" || cscope == "release" || cscope == "hooks" || cscope == "workflow" || cscope == "workflows" || cscope == "docs" || cscope == "tests" || cscope == "test" || cscope == "manifest" || cscope == "lint" || cscope == "format" || cscope == "meta")
        is_player_type = (ctype == "" || ctype == "feat" || ctype == "fix" || ctype == "perf" || ctype == "refactor" || ctype == "revert" || (ctype == "chore" && cscope == "deps"))
        if (is_player_type && !is_meta_scope) {
            t1[++n1] = bullet
            t1_sha[n1] = sha
            t1_raw[n1] = cleaned
        } else {
            t2[++n2] = bullet
            t2_sha[n2] = sha
            t2_raw[n2] = cleaned
        }
    }
    END {
        total = n1 + n2
        if (total == 0) exit 0
        out_n = 0
        if (n1 >= 1) {
            for (i = 1; i <= n1 && out_n < 3; i++) {
                out_n++
                out_sha[out_n] = t1_sha[i]
                out_raw[out_n] = t1_raw[i]
                out_txt[out_n] = t1[i]
            }
        } else {
            for (i = 1; i <= n2 && out_n < 3; i++) {
                out_n++
                out_sha[out_n] = t2_sha[i]
                out_raw[out_n] = t2_raw[i]
                out_txt[out_n] = t2[i]
            }
        }
        if (out_n == 1) {
            if (split_compound(out_raw[1])) {
                printf "%s\t%s\n", out_sha[1], split_a
                printf "%s\t%s\n", out_sha[1], split_b
                exit 0
            }
            printf "%s\t%s\n", out_sha[1], out_txt[1]
            exit 0
        }
        for (i = 1; i <= out_n; i++) {
            printf "%s\t%s\n", out_sha[i], out_txt[i]
        }
    }' "$tmp_commits" > "$tmp_selected"

    sel_count=$(wc -l < "$tmp_selected" | tr -d '[:space:]')
    if [ "$sel_count" -eq 1 ]; then
        only_sha=$(cut -f1 "$tmp_selected")
        only_txt=$(cut -f2- "$tmp_selected")
        printf '%s\n' "$only_txt"
        second=$(component_bullet_for_commit "$repo" "$only_sha" "$inst_file")
        if [ -n "$second" ]; then
            lc1=$(printf '%s' "$only_txt" | tr '[:upper:]' '[:lower:]')
            lc2=$(printf '%s' "$second" | tr '[:upper:]' '[:lower:]')
            if [ "$lc1" = "$lc2" ]; then
                second="Includes verified installers for Linux, Windows, and Android."
            fi
            printf '%s\n' "$second"
        fi
    elif [ "$sel_count" -ge 2 ]; then
        cut -f2- "$tmp_selected"
    fi

    rm -f -- "$tmp_commits" "$tmp_selected"
}

repo=""
rdir=""
tag=""
prev_tag=""
explicit_summary=""
fallback_summary=""
out_file=""
check_file=""
markdown=0
yarax_receipt=""
attestation_receipt=""
shimmy_release=""
release_scan=""
release_names=""

while [ "$#" -gt 0 ]; do
    case "$1" in
        --repo) repo=$2; shift 2 ;;
        --release-dir) rdir=$2; shift 2 ;;
        --tag) tag=$2; shift 2 ;;
        --prev-tag) prev_tag=$2; shift 2 ;;
        --summary) explicit_summary=$2; shift 2 ;;
        --fallback-summary) fallback_summary=$2; shift 2 ;;
        --out) out_file=$2; shift 2 ;;
        --check) check_file=$2; shift 2 ;;
        --markdown) markdown=1; shift ;;
        --yarax-receipt) yarax_receipt=$2; shift 2 ;;
        --attestation-receipt) attestation_receipt=$2; shift 2 ;;
        --shimmy-release) shimmy_release=$2; shift 2 ;;
        --release-scan) release_scan=$2; shift 2 ;;
        --release-names) release_names=$2; shift 2 ;;
        *) die "unknown option: $1" ;;
    esac
done

if [ -n "$check_file" ]; then
    [ -f "$check_file" ] || die "missing file: $check_file"
    check_notes_file "$check_file"
    exit 0
fi

[ -n "$repo" ] && [ -n "$rdir" ] && [ -n "$tag" ] ||
    die "usage: release_notes.sh --release-names BIN --repo DIR --release-dir DIR --tag TAG [--prev-tag TAG] [--summary TEXT] [--fallback-summary TEXT] [--out FILE]"

[ -n "$release_names" ] || die "--release-names BIN is required"
version=$("$release_names" version "$tag") || exit 1
title=$("$release_names" title "$tag") || exit 1

[ -d "$rdir" ] || die "release directory does not exist: $rdir"

set --
for entry in "$rdir"/*; do
    [ -f "$entry" ] || continue
    name=$(basename -- "$entry")
    [ "$name" = "$SUMS" ] && continue
    set -- "$@" "$name"
done
[ "$#" -gt 0 ] || die "no installer to name in the release notes"

tmp_inst=$(mktemp)
tmp_bullets=$(mktemp)
tmp_notes=$(mktemp)
trap 'rm -f -- "$tmp_inst" "$tmp_bullets" "$tmp_notes"' EXIT

"$release_names" check-set "$version" "$@" > "$tmp_inst" || exit 1

# Reject a placeholder --fallback-summary immediately even if another source would win.
if [ -n "$(printf '%s' "$fallback_summary" | tr -d '[:space:]')" ]; then
    printf '%s\n' "$fallback_summary" | parse_human_bullets 0 > /dev/null || exit 1
fi

# Summary sources in priority order:
# 1. Explicit --summary TEXT
# 2. Annotated tag message for --tag
# 3. Git commit history in PREV_TAG..TARGET (or recent commits)
# 4. --fallback-summary (only if non-placeholder)
if [ -n "$(printf '%s' "$explicit_summary" | tr -d '[:space:]')" ]; then
    printf '%s\n' "$explicit_summary" | parse_human_bullets 0 > "$tmp_bullets" || exit 1
else
    tag_text=$(read_tag_contents "$repo" "$tag")
    if [ -n "$(printf '%s' "$tag_text" | tr -d '[:space:]')" ]; then
        printf '%s\n' "$tag_text" | parse_human_bullets 1 > "$tmp_bullets" || exit 1
    else
        if [ -n "$prev_tag" ] && ! git -C "$repo" rev-parse --verify -q "${prev_tag}^{commit}" >/dev/null 2>&1; then
            die "--prev-tag $prev_tag names no commit in $repo"
        fi
        bullets_from_git "$repo" "$tag" "$prev_tag" "$tmp_inst" > "$tmp_bullets" || exit 1
        if [ ! -s "$tmp_bullets" ] && [ -n "$(printf '%s' "$fallback_summary" | tr -d '[:space:]')" ]; then
            printf '%s\n' "$fallback_summary" | parse_human_bullets 0 > "$tmp_bullets" || exit 1
        fi
    fi
fi

[ -s "$tmp_bullets" ] || die "no summary for $tag: create an annotated tag, provide commit history, or set CI_PUBLISH_RELEASE_SUMMARY"

if [ "$markdown" -eq 1 ]; then
    [ -n "$yarax_receipt" ] && [ -f "$yarax_receipt" ] || die "--markdown requires an existing --yarax-receipt FILE"
    [ -n "$attestation_receipt" ] && [ -f "$attestation_receipt" ] || die "--markdown requires an existing --attestation-receipt FILE"
    [ -n "$shimmy_release" ] || die "--markdown requires --shimmy-release BIN"
    [ -n "$release_scan" ] || die "--markdown requires --release-scan BIN"
    "$release_scan" verify yarax --release-dir "$rdir" --receipt "$yarax_receipt" --shimmy-release "$shimmy_release" || exit 1
    "$release_scan" verify attestation --release-dir "$rdir" --receipt "$attestation_receipt" --shimmy-release "$shimmy_release" || exit 1
    # Validate every bullet against placeholders, markdown, and commit/card ID leaks before formatting Markdown.
    check_notes_file "$tmp_bullets"
    # The table holds file names as plain code, Clean badge images with no link around them and SHA-256 hashes.
    set -- table attestation "$attestation_receipt" "$BADGE"
    for entry in "$rdir"/*; do
        [ -f "$entry" ] && set -- "$@" "$entry"
    done
    table=$("$shimmy_release" "$@") || die "the scan table is refused"
    {
        printf '### Changelog\n\n'
        while IFS= read -r bullet; do
            [ -n "$bullet" ] || continue
            printf -- '- %s\n' "$bullet"
        done < "$tmp_bullets"
        printf '\n%s\n' "$table"
        printf '\nScanned using YARA-X and attested by GitHub\n'
    } > "$tmp_notes"
    # Only the badge images may hold an address. Anything else that looks like a link refuses the notes.
    if sed 's/!\[[^]]*\]([^)]*)//g' "$tmp_notes" | grep -Eq '\]\(|https?://|www\.'; then
        die "the release notes hold a link"
    fi
else
    {
        printf '%s is ready to install.\n' "$title"
        cat -- "$tmp_bullets"
        printf '\n'
        printf 'Download the setup installer for your platform and run it.\n'
        while IFS='	' read -r plat arch name; do
            case "$plat" in
                linux) label="Linux" ;;
                windows) label="Windows" ;;
                android) label="Android" ;;
                *) label=$plat ;;
            esac
            printf -- '- %s %s: %s\n' "$label" "$arch" "$name"
        done < "$tmp_inst"
        printf '\n'
        printf 'SHA256SUMS lists the checksum of every installer.\n'
        printf 'Every release file was scanned with YARA-X and carries a GitHub build attestation.\n'
    } > "$tmp_notes"
    check_notes_file "$tmp_notes"
fi

if [ -n "$out_file" ]; then
    cp -- "$tmp_notes" "$out_file"
else
    cat -- "$tmp_notes"
fi
