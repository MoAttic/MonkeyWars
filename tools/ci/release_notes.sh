#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Minimal plain release notes for a hosted MonkeyWars release (Playbook Releases).
#
# Usage:
#   release_notes.sh --repo DIR --release-dir DIR --tag TAG [--summary TEXT] [--fallback-summary TEXT] [--vt-links FILE] [--out FILE]
#   release_notes.sh --markdown --repo DIR --release-dir DIR --tag TAG --receipt FILE --run-url URL --repo-url URL [--summary TEXT] [--fallback-summary TEXT] [--out FILE]
#   release_notes.sh --check FILE
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
NAMES="$HERE/release_names.sh"
VSCAN="$HERE/virus_scan.sh"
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
    }' "$f"
}

first_sentence() {
    awk '
    {
        for (i = 1; i <= NF; i++) {
            s = (s == "" ? $i : s " " $i)
        }
    }
    END {
        if (s == "") exit 0
        out = ""
        n = length(s)
        for (i = 1; i <= n; i++) {
            ch = substr(s, i, 1)
            out = out ch
            if ((ch == "." || ch == "!" || ch == "?") && i < n && substr(s, i + 1, 1) ~ /[[:space:]]/) {
                break
            }
        }
        print out
    }'
}

read_tag_paragraph() {
    repo=$1
    tag=$2
    obj=$(git -C "$repo" for-each-ref --format='%(objecttype)' "refs/tags/$tag" 2>/dev/null || true)
    if [ "$obj" != "tag" ]; then
        return 0
    fi
    git -C "$repo" for-each-ref --format='%(contents)' "refs/tags/$tag" 2>/dev/null | awk '
    {
        sub(/\r$/, "")
        s = $0
        gsub(/^[[:space:]]+|[[:space:]]+$/, "", s)
        if (substr(s, 1, 1) == "#") next
        if (s == "") {
            if (started) exit 0
            next
        }
        started = 1
        out = (out == "" ? s : out " " s)
    }
    END {
        if (out != "") print out
    }'
}

repo=""
rdir=""
tag=""
explicit_summary=""
fallback_summary=""
vt_links=""
out_file=""
check_file=""
markdown=0
receipt=""
run_url=""
repo_url=""

while [ "$#" -gt 0 ]; do
    case "$1" in
        --repo) repo=$2; shift 2 ;;
        --release-dir) rdir=$2; shift 2 ;;
        --tag) tag=$2; shift 2 ;;
        --summary) explicit_summary=$2; shift 2 ;;
        --fallback-summary) fallback_summary=$2; shift 2 ;;
        --vt-links) vt_links=$2; shift 2 ;;
        --out) out_file=$2; shift 2 ;;
        --check) check_file=$2; shift 2 ;;
        --markdown) markdown=1; shift ;;
        --receipt) receipt=$2; shift 2 ;;
        --run-url) run_url=$2; shift 2 ;;
        --repo-url) repo_url=$2; shift 2 ;;
        *) die "unknown option: $1" ;;
    esac
done

if [ -n "$check_file" ]; then
    [ -f "$check_file" ] || die "missing file: $check_file"
    check_notes_file "$check_file"
    exit 0
fi

[ -n "$repo" ] && [ -n "$rdir" ] && [ -n "$tag" ] ||
    die "usage: release_notes.sh --repo DIR --release-dir DIR --tag TAG [--summary TEXT] [--fallback-summary TEXT] [--vt-links FILE] [--out FILE]"

version=$(sh "$NAMES" version "$tag") || exit 1
title=$(sh "$NAMES" title "$tag") || exit 1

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
tmp_notes=$(mktemp)
trap 'rm -f -- "$tmp_inst" "$tmp_notes"' EXIT

sh "$NAMES" check-set "$version" "$@" > "$tmp_inst" || exit 1

summary=""
if [ -n "$(printf '%s' "$explicit_summary" | tr -d '[:space:]')" ]; then
    summary=$(printf '%s\n' "$explicit_summary" | first_sentence)
else
    para=$(read_tag_paragraph "$repo" "$tag")
    if [ -n "$para" ]; then
        summary=$(printf '%s\n' "$para" | first_sentence)
    elif [ -n "$(printf '%s' "$fallback_summary" | tr -d '[:space:]')" ]; then
        summary=$(printf '%s\n' "$fallback_summary" | first_sentence)
    fi
fi
[ -n "$summary" ] || die "no summary for $tag: create an annotated tag or set CI_PUBLISH_RELEASE_SUMMARY"

receipt_sha_for() {
    awk -v target="$2" '
    NR > 1 && $2 == target && $3 == "OK" && $1 ~ /^[0-9a-f]{64}$/ {
        print $1
        found = 1
        exit 0
    }
    END { if (!found) exit 1 }' "$1"
}

if [ "$markdown" -eq 1 ]; then
    [ -n "$receipt" ] && [ -f "$receipt" ] || die "--markdown requires an existing --receipt FILE"
    [ -n "$run_url" ] || die "--markdown requires --run-url URL"
    [ -n "$repo_url" ] || die "--markdown requires --repo-url URL"
    sh "$VSCAN" verify --release-dir "$rdir" --receipt "$receipt" || exit 1
    repo_base=${repo_url%/}
    dl_base="${repo_base}/releases/download/${tag}"
    badge_top="[![Virus Scan: Clean](https://img.shields.io/badge/Virus_Scan-All_Files_Clean-2ea44f?style=for-the-badge)](${run_url})"
    badge_row="[![Clean](https://img.shields.io/badge/Clean-0_threats-2ea44f)](${run_url})"
    # Validate the summary line itself against commit/card ID leaks before formatting Markdown.
    printf '%s\n' "$summary" > "$tmp_notes"
    check_notes_file "$tmp_notes"
    {
        printf '### Changelog\n\n'
        printf -- '- %s\n\n' "$summary"
        printf '%s\n\n' "$badge_top"
        printf '| File | Scan | SHA-256 |\n'
        printf '| --- | --- | --- |\n'
        for plat_want in windows linux android; do
            while IFS='	' read -r plat arch name; do
                [ "$plat" = "$plat_want" ] || continue
                sha=$(receipt_sha_for "$receipt" "$name") || die "receipt missing OK entry for $name"
                printf '| [%s](%s/%s) | %s | `%s` |\n' "$name" "$dl_base" "$name" "$badge_row" "$sha"
            done < "$tmp_inst"
        done
        printf '\nScanned using [ClamAV](https://github.com/Cisco-Talos/clamav)\n'
    } > "$tmp_notes"
else
    {
        printf '%s is ready to install.\n' "$title"
        printf '%s\n' "$summary"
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
        printf 'Every installer passed a ClamAV virus scan before release.\n'
        if [ -n "$vt_links" ] && [ -s "$vt_links" ]; then
            printf 'VirusTotal reports for each installer follow.\n'
            LC_ALL=C sort "$vt_links" | while IFS='	' read -r name url; do
                [ -n "$name" ] || continue
                printf -- '- %s: %s\n' "$name" "$url"
            done
        fi
    } > "$tmp_notes"
    check_notes_file "$tmp_notes"
fi

if [ -n "$out_file" ]; then
    cp -- "$tmp_notes" "$out_file"
else
    cat -- "$tmp_notes"
fi
