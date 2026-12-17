#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Free local ClamAV gate and opt-in VirusTotal check for a hosted release (Playbook Releases).
#
# Usage:
#   virus_scan.sh scan --release-dir DIR --receipt FILE [--clamscan BIN]
#   virus_scan.sh verify --release-dir DIR --receipt FILE
#   virus_scan.sh assets --release-dir DIR
#   virus_scan.sh virustotal --release-dir DIR
set -eu

SUMS="SHA256SUMS"
VT_API="${VIRUSTOTAL_API_BASE:-https://www.virustotal.com/api/v3}"
VT_GUI="https://www.virustotal.com/gui/file"
VT_DIRECT_LIMIT=33554432

die() {
    printf 'virus_scan: %s\n' "$*" >&2
    exit 1
}

resolve_dir() {
    (CDPATH= cd -- "$1" 2>/dev/null && pwd -P) || die "release directory does not exist: $1"
}

resolve_path() {
    p=$1
    d=$(dirname -- "$p")
    b=$(basename -- "$p")
    rd=$(CDPATH= cd -- "$d" 2>/dev/null && pwd -P) || die "parent directory does not exist: $d"
    printf '%s/%s\n' "$rd" "$b"
}

sha256_of() {
    sha256sum -- "$1" | awk '{print $1}'
}

# Print sorted "<sha256>  <name>" lines for every verified asset including SHA256SUMS.
release_assets() {
    rdir=$(resolve_dir "$1")
    sums="$rdir/$SUMS"
    [ -f "$sums" ] && [ ! -L "$sums" ] || die "missing $SUMS in $rdir"

    tmp_listed=$(mktemp)
    tmp_present=$(mktemp)
    trap 'rm -f -- "$tmp_listed" "$tmp_present"' EXIT

    # Validate SHA256SUMS syntax and uniqueness.
    awk -v sums="$SUMS" -v rdir="$rdir" '
    {
        sub(/\r$/, "")
        if ($0 !~ /^[0-9a-f]{64}  [^\n\/]+$/) {
            printf "virus_scan: malformed %s line %d in %s\n", sums, NR, rdir > "/dev/stderr"
            exit 1
        }
        digest = substr($0, 1, 64)
        name = substr($0, 67)
        if (name in seen || name == sums) {
            printf "virus_scan: %s lists %s twice or lists itself\n", sums, name > "/dev/stderr"
            exit 1
        }
        seen[name] = digest
        printf "%s\t%s\n", name, digest
    }' "$sums" | LC_ALL=C sort > "$tmp_listed"

    # Check every directory entry is a regular non-symlink file and is listed in SHA256SUMS.
    for entry in "$rdir"/* "$rdir"/.[!.]* "$rdir"/..?*; do
        [ -e "$entry" ] || [ -L "$entry" ] || continue
        name=$(basename -- "$entry")
        if [ -L "$entry" ] || [ ! -f "$entry" ]; then
            die "$name in $rdir is not a regular file"
        fi
        printf '%s\n' "$name" >> "$tmp_present"
    done

    # Check no unlisted files exist.
    awk -v sums="$SUMS" -v rdir="$rdir" '
    NR == FNR { listed[$1] = 1; next }
    {
        if ($0 != sums && !($0 in listed)) {
            printf "virus_scan: %s in %s is not in %s\n", $0, rdir, sums > "/dev/stderr"
            exit 1
        }
    }' "$tmp_listed" "$tmp_present"

    # Verify every listed file exists and matches its SHA-256.
    tmp_out=$(mktemp)
    while IFS='	' read -r name expected; do
        [ -n "$name" ] || continue
        fpath="$rdir/$name"
        if [ ! -f "$fpath" ] || [ -L "$fpath" ]; then
            rm -f -- "$tmp_out"
            die "asset $name listed in $SUMS is missing from $rdir"
        fi
        actual=$(sha256_of "$fpath")
        if [ "$actual" != "$expected" ]; then
            rm -f -- "$tmp_out"
            die "sha256 mismatch for $name: $SUMS has $expected, the file is $actual"
        fi
        printf '%s  %s\n' "$actual" "$name" >> "$tmp_out"
    done < "$tmp_listed"

    sums_sha=$(sha256_of "$sums")
    printf '%s  %s\n' "$sums_sha" "$SUMS" >> "$tmp_out"

    LC_ALL=C sort -k2,2 "$tmp_out"
    rm -f -- "$tmp_out" "$tmp_listed" "$tmp_present"
    trap - EXIT
}

cmd_scan() {
    rdir=""
    receipt=""
    clamscan="clamscan"
    while [ "$#" -gt 0 ]; do
        case "$1" in
            --release-dir) rdir=$2; shift 2 ;;
            --receipt) receipt=$2; shift 2 ;;
            --clamscan) clamscan=$2; shift 2 ;;
            *) die "unknown option: $1" ;;
        esac
    done
    [ -n "$rdir" ] && [ -n "$receipt" ] || die "usage: virus_scan.sh scan --release-dir DIR --receipt FILE [--clamscan BIN]"

    rdir_abs=$(resolve_dir "$rdir")
    receipt_abs=$(resolve_path "$receipt")
    receipt_dir=$(dirname -- "$receipt_abs")
    if [ "$receipt_dir" = "$rdir_abs" ]; then
        die "the receipt $receipt_abs must sit outside the release directory it covers"
    fi

    tmp_before=$(mktemp)
    tmp_stdout=$(mktemp)
    tmp_stderr=$(mktemp)
    tmp_receipt=$(mktemp)
    trap 'rm -f -- "$tmp_before" "$tmp_stdout" "$tmp_stderr" "$tmp_receipt"' EXIT

    release_assets "$rdir_abs" > "$tmp_before"

    if ! command -v "$clamscan" >/dev/null 2>&1 && [ ! -x "$clamscan" ]; then
        die "clamscan cannot run: $clamscan not found. Install clamav and its signatures on the build host"
    fi
    ver_rc=0
    ver_out=$("$clamscan" --version 2>"$tmp_stderr") || ver_rc=$?
    ver_line=$(printf '%s\n' "$ver_out" | awk 'NF { print; exit }')
    case "$ver_line" in
        ClamAV*) [ "$ver_rc" -eq 0 ] || die "clamscan --version did not answer a ClamAV line (exit $ver_rc): '$ver_line'" ;;
        *) die "clamscan --version did not answer a ClamAV line (exit $ver_rc): '$ver_line'" ;;
    esac

    set -- --stdout --no-summary --alert-exceeds-max=yes --max-filesize=2000M --max-scansize=2000M --
    while IFS= read -r line; do
        name=${line#*  }
        set -- "$@" "$rdir_abs/$name"
    done < "$tmp_before"

    scan_rc=0
    "$clamscan" "$@" >"$tmp_stdout" 2>"$tmp_stderr" || scan_rc=$?

    # Parse and verify every verdict line.
    awk -v rdir="$rdir_abs" -v rc="$scan_rc" '
    NR == FNR {
        name = substr($0, 67)
        full = rdir "/" name
        want[full] = name
        order[++n] = full
        next
    }
    {
        idx = 0
        for (i = length($0) - 1; i >= 1; i--) {
            if (substr($0, i, 2) == ": ") {
                idx = i
                break
            }
        }
        if (idx == 0) next
        p = substr($0, 1, idx - 1)
        v = substr($0, idx + 2)
        gsub(/^[[:space:]]+|[[:space:]]+$/, "", v)
        if (p in want) {
            if (p in seen) {
                printf "virus_scan: clamscan answered %s twice\n", want[p] > "/dev/stderr"
                exit 1
            }
            seen[p] = v
        }
    }
    END {
        bad = ""
        for (i = 1; i <= n; i++) {
            p = order[i]
            if ((p in seen) && seen[p] != "OK") {
                item = want[p] ": " seen[p]
                bad = (bad == "" ? item : bad ", " item)
            }
        }
        if (bad != "") {
            printf "virus_scan: clamscan refused the release: %s\n", bad > "/dev/stderr"
            exit 1
        }
        miss = ""
        for (i = 1; i <= n; i++) {
            p = order[i]
            if (!(p in seen)) {
                miss = (miss == "" ? want[p] : miss ", " want[p])
            }
        }
        if (miss != "") {
            printf "virus_scan: clamscan gave no verdict for %s\n", miss > "/dev/stderr"
            exit 1
        }
    }' "$tmp_before" "$tmp_stdout"

    if [ "$scan_rc" -ne 0 ]; then
        detail=$(cat "$tmp_stderr" "$tmp_stdout" | head -c 400)
        die "clamscan exited $scan_rc: $detail"
    fi

    # Verify assets did not change during the scan.
    changed=""
    while IFS= read -r line; do
        digest=${line%%  *}
        name=${line#*  }
        now=$(sha256_of "$rdir_abs/$name")
        if [ "$now" != "$digest" ]; then
            changed="${changed:+$changed, }$name"
        fi
    done < "$tmp_before"
    if [ -n "$changed" ]; then
        die "assets changed during the scan: $changed"
    fi

    {
        printf '%s\n' "$ver_line"
        while IFS= read -r line; do
            printf '%s  OK\n' "$line"
        done < "$tmp_before"
    } > "$tmp_receipt"

    cp -- "$tmp_receipt" "$receipt_abs.tmp"
    mv -- "$receipt_abs.tmp" "$receipt_abs"
    cat -- "$receipt_abs"
}

cmd_verify() {
    rdir=""
    receipt=""
    while [ "$#" -gt 0 ]; do
        case "$1" in
            --release-dir) rdir=$2; shift 2 ;;
            --receipt) receipt=$2; shift 2 ;;
            *) die "unknown option: $1" ;;
        esac
    done
    [ -n "$rdir" ] && [ -n "$receipt" ] || die "usage: virus_scan.sh verify --release-dir DIR --receipt FILE"
    [ -f "$receipt" ] || die "missing virus scan receipt $receipt"

    tmp_assets=$(mktemp)
    trap 'rm -f -- "$tmp_assets"' EXIT
    release_assets "$rdir" > "$tmp_assets"

    awk -v receipt="$receipt" '
    NR == FNR {
        digest = substr($0, 1, 64)
        name = substr($0, 67)
        assets[name] = digest
        order[++n] = name
        next
    }
    FNR == 1 {
        sub(/\r$/, "")
        if ($0 !~ /^ClamAV/) {
            printf "virus_scan: virus scan receipt %s does not start with a ClamAV version line\n", receipt > "/dev/stderr"
            exit 1
        }
        saw_header = 1
        next
    }
    {
        sub(/\r$/, "")
        if ($0 !~ /^[0-9a-f]{64}  [^\n\/]+  [^[:space:]]+$/) {
            printf "virus_scan: malformed virus scan receipt line %d: %s\n", FNR, $0 > "/dev/stderr"
            exit 1
        }
        digest = substr($0, 1, 64)
        rest = substr($0, 67)
        sp = 0
        for (i = length(rest) - 1; i >= 1; i--) {
            if (substr(rest, i, 2) == "  ") {
                sp = i
                break
            }
        }
        if (sp == 0) {
            printf "virus_scan: malformed virus scan receipt line %d: %s\n", FNR, $0 > "/dev/stderr"
            exit 1
        }
        name = substr(rest, 1, sp - 1)
        verdict = substr(rest, sp + 2)
        if (verdict != "OK") {
            printf "virus_scan: virus scan receipt gives %s the verdict %s\n", name, verdict > "/dev/stderr"
            exit 1
        }
        if (name in seen) {
            printf "virus_scan: virus scan receipt names %s twice\n", name > "/dev/stderr"
            exit 1
        }
        if (!(name in assets)) {
            printf "virus_scan: virus scan receipt names %s, which is not attached\n", name > "/dev/stderr"
            exit 1
        }
        if (digest != assets[name]) {
            printf "virus_scan: virus scan receipt sha256 for %s does not match the attached file\n", name > "/dev/stderr"
            exit 1
        }
        seen[name] = 1
    }
    END {
        if (!saw_header) {
            printf "virus_scan: virus scan receipt %s does not start with a ClamAV version line\n", receipt > "/dev/stderr"
            exit 1
        }
        miss = ""
        for (i = 1; i <= n; i++) {
            name = order[i]
            if (!(name in seen)) {
                miss = (miss == "" ? name : miss ", " name)
            }
        }
        if (miss != "") {
            printf "virus_scan: virus scan receipt misses %s\n", miss > "/dev/stderr"
            exit 1
        }
    }' "$tmp_assets" "$receipt"
}

cmd_virustotal() {
    rdir=""
    while [ "$#" -gt 0 ]; do
        case "$1" in
            --release-dir) rdir=$2; shift 2 ;;
            *) die "unknown option: $1" ;;
        esac
    done
    [ -n "$rdir" ] || die "usage: virus_scan.sh virustotal --release-dir DIR"
    api_key=$(printf '%s' "${VIRUSTOTAL_API_KEY:-}" | sed 's/^[[:space:]]*//;s/[[:space:]]*$//')
    [ -n "$api_key" ] || die "CI_PUBLISH_VIRUSTOTAL=1 needs VIRUSTOTAL_API_KEY from Secrets"
    curl_bin="${CI_VIRUSTOTAL_CURL:-curl}"

    rdir_abs=$(resolve_dir "$rdir")
    tmp_assets=$(mktemp)
    tmp_body=$(mktemp)
    trap 'rm -f -- "$tmp_assets" "$tmp_body"' EXIT
    release_assets "$rdir_abs" > "$tmp_assets"

    while IFS= read -r line; do
        digest=${line%%  *}
        name=${line#*  }
        [ "$name" = "$SUMS" ] && continue
        fpath="$rdir_abs/$name"
        status=$("$curl_bin" -sS -o "$tmp_body" -w '%{http_code}' \
            -H "x-apikey: $api_key" -H "accept: application/json" \
            "$VT_API/files/$digest")
        if [ "$status" = "200" ]; then
            flagged=$(jq -er '((.data.attributes.last_analysis_stats.malicious // 0) + (.data.attributes.last_analysis_stats.suspicious // 0))' "$tmp_body" 2>/dev/null) ||
                die "VirusTotal report of $name answered invalid JSON"
            if [ "$flagged" -gt 0 ]; then
                die "VirusTotal engines flag $name: $flagged malicious or suspicious"
            fi
        elif [ "$status" = "404" ]; then
            size=$(wc -c < "$fpath" | tr -d '[:space:]')
            upload_url="$VT_API/files"
            if [ "$size" -gt "$VT_DIRECT_LIMIT" ]; then
                u_status=$("$curl_bin" -sS -o "$tmp_body" -w '%{http_code}' \
                    -H "x-apikey: $api_key" -H "accept: application/json" \
                    "$VT_API/files/upload_url")
                [ "$u_status" = "200" ] || die "VirusTotal upload url answered HTTP $u_status"
                upload_url=$(jq -er '.data // empty' "$tmp_body" 2>/dev/null) ||
                    die "VirusTotal upload url answered invalid JSON"
                case "$upload_url" in
                    https://*) ;;
                    *) die "VirusTotal upload url for $name is not https: $upload_url" ;;
                esac
            fi
            p_status=$("$curl_bin" -sS -o "$tmp_body" -w '%{http_code}' \
                -X POST -H "x-apikey: $api_key" -H "accept: application/json" \
                -F "file=@$fpath;filename=$name;type=application/octet-stream" \
                "$upload_url")
            [ "$p_status" = "200" ] || die "VirusTotal upload of $name answered HTTP $p_status"
            jq -e . "$tmp_body" >/dev/null 2>&1 || die "VirusTotal upload of $name answered invalid JSON"
        else
            die "VirusTotal report of $name answered HTTP $status"
        fi
        printf '%s\t%s/%s\n' "$name" "$VT_GUI" "$digest"
    done < "$tmp_assets"
}

[ "$#" -ge 1 ] || die "usage: virus_scan.sh scan|verify|assets|virustotal ..."
sub=$1
shift
case "$sub" in
    scan) cmd_scan "$@" ;;
    verify) cmd_verify "$@" ;;
    assets)
        rdir=""
        while [ "$#" -gt 0 ]; do
            case "$1" in
                --release-dir) rdir=$2; shift 2 ;;
                *) die "unknown option: $1" ;;
            esac
        done
        [ -n "$rdir" ] || die "usage: virus_scan.sh assets --release-dir DIR"
        release_assets "$rdir"
        ;;
    virustotal) cmd_virustotal "$@" ;;
    *) die "unknown command: $sub" ;;
esac
