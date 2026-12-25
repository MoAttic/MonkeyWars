#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# YARA-X scan and GitHub Artifact Attestation checks for a hosted release.
#
# Usage:
#   release_scan.sh assets --release-dir DIR
#   release_scan.sh scan --release-dir DIR --rules FILE --receipt FILE [--yr BIN]
#   release_scan.sh attest --release-dir DIR --receipt FILE --repo OWNER/NAME --attestation-id ID [--gh BIN]
#   release_scan.sh verify yarax|attestation --release-dir DIR --receipt FILE --shimmy-release BIN
#
# Every command first proves that SHA256SUMS lists every file of the release directory with its exact digest.
# The receipts hold one line per file, SHA256SUMS included. The verify command hands a receipt to the Shimmy
# release tool, which refuses a missing file, a changed digest, a match, an error or an empty attestation id.
# The script starts as few processes as it can so its unit test stays fast.
set -eu

SUMS="SHA256SUMS"
RDIR=""
ASSETS=""
NL='
'

die() {
    printf 'release_scan: %s\n' "$*" >&2
    exit 1
}

# Sets RDIR to the absolute release directory and ASSETS to the "<sha256>  <name>" lines of every file of the
# release, SHA256SUMS last, after checking SHA256SUMS against the files.
release_assets() {
    [ -d "$1" ] || die "release directory does not exist: $1"
    case $1 in
        /*) RDIR=$1 ;;
        *) RDIR=$PWD/$1 ;;
    esac
    [ -f "$RDIR/$SUMS" ] && [ ! -L "$RDIR/$SUMS" ] || die "missing $SUMS in $RDIR"
    # The listing holds "<sha256>  <absolute path>" lines in SHA256SUMS order.
    listed=$(awk -v sums="$SUMS" -v dir="$RDIR" '
    {
        sub(/\r$/, "")
        if ($0 !~ /^[0-9a-f]{64}  [^\/]+$/) { printf "release_scan: malformed %s line %d\n", sums, NR > "/dev/stderr"; exit 1 }
        name = substr($0, 67)
        if (name in seen || name == sums) { printf "release_scan: %s lists %s twice or lists itself\n", sums, name > "/dev/stderr"; exit 1 }
        seen[name] = 1
        print substr($0, 1, 66) dir "/" name
    }' "$RDIR/$SUMS") || exit 1
    [ -n "$listed" ] || die "$SUMS lists no file"
    present=0
    for entry in "$RDIR"/* "$RDIR"/.[!.]* "$RDIR"/..?*; do
        [ -e "$entry" ] || [ -L "$entry" ] || continue
        [ -f "$entry" ] && [ ! -L "$entry" ] || die "${entry##*/} in $RDIR is not a regular file"
        present=$((present + 1))
    done
    set --
    listed_count=0
    while IFS= read -r line; do
        set -- "$@" "${line#*  }"
        listed_count=$((listed_count + 1))
    done <<EOF
$listed
EOF
    [ "$present" -eq $((listed_count + 1)) ] || die "the files of $RDIR and the lines of $SUMS do not match"
    # One sha256sum run hashes every listed file and SHA256SUMS, and the digests are compared with the listing.
    actual=$(sha256sum -- "$@" "$RDIR/$SUMS") || die "a file of $RDIR is missing or unreadable"
    [ "${actual%"$NL"*}" = "$listed" ] || die "a file of $RDIR does not match its $SUMS digest"
    ASSETS=""
    while IFS= read -r line; do
        name=${line#*  }
        ASSETS="${ASSETS}${line%%  *}  ${name#"$RDIR"/}$NL"
    done <<EOF
$actual
EOF
    ASSETS=${ASSETS%"$NL"}
}

# Sets BODY to the receipt lines of every release file with one status word.
receipt_lines() {
    BODY=""
    while IFS= read -r line; do
        BODY="${BODY}${line%%  *}  ${line#*  }  $1
"
    done <<EOF
$ASSETS
EOF
}

# Write the receipt through a temporary file so a refusal leaves none behind. The receipt sits outside the release.
write_receipt() {
    receipt_dir=.
    case $1 in */*) receipt_dir=${1%/*} ;; esac
    [ -d "$receipt_dir" ] || die "parent directory does not exist: $receipt_dir"
    [ ! "$receipt_dir" -ef "$RDIR" ] || die "the receipt $1 must sit outside the release directory it covers"
    printf '%s' "$2" > "$1.tmp"
    mv -- "$1.tmp" "$1"
}

need_value() {
    [ "$#" -ge 2 ] || die "option $1 needs a value"
}

cmd_scan() {
    rdir="" rules="" receipt="" yr="yr"
    while [ "$#" -gt 0 ]; do
        need_value "$@"
        case "$1" in
            --release-dir) rdir=$2 ;;
            --rules) rules=$2 ;;
            --receipt) receipt=$2 ;;
            --yr) yr=$2 ;;
            *) die "unknown option: $1" ;;
        esac
        shift 2
    done
    [ -n "$rdir" ] && [ -n "$rules" ] && [ -n "$receipt" ] || die "usage: release_scan.sh scan --release-dir DIR --rules FILE --receipt FILE [--yr BIN]"
    [ -s "$rules" ] || die "missing or empty YARA-X rules file: $rules"
    release_assets "$rdir"
    # Each file is scanned on its own so a match or an error names the file. Matches print on stdout; compiler
    # warnings on stderr are kept separate so benign ruleset warnings do not masquerade as matches, while stderr
    # is reported when yr exits non-zero.
    errfile="${TMPDIR:-/tmp}/release_scan.$$.err"
    trap 'rm -f -- "$errfile"' EXIT
    trap 'exit 143' HUP INT TERM
    while IFS= read -r line; do
        name=${line#*  }
        if ! out=$("$yr" scan "$rules" "$RDIR/$name" 2>"$errfile"); then
            err=""
            [ ! -s "$errfile" ] || err=$(cat "$errfile")
            rm -f -- "$errfile"
            die "YARA-X scan failed for $name: ${out}${out:+ }${err}"
        fi
        [ -z "$out" ] || { rm -f -- "$errfile"; die "YARA-X rule matched $name: $out"; }
    done <<EOF
$ASSETS
EOF
    rm -f -- "$errfile"
    ruleset=$(sha256sum -- "$rules")
    receipt_lines clean
    write_receipt "$receipt" "Scanner: YARA-X
Ruleset: ${ruleset%%  *}
${BODY}Matches: 0
Errors: 0
"
}

cmd_attest() {
    rdir="" receipt="" repo="" id="" gh="gh"
    while [ "$#" -gt 0 ]; do
        need_value "$@"
        case "$1" in
            --release-dir) rdir=$2 ;;
            --receipt) receipt=$2 ;;
            --repo) repo=$2 ;;
            --attestation-id) id=$2 ;;
            --gh) gh=$2 ;;
            *) die "unknown option: $1" ;;
        esac
        shift 2
    done
    [ -n "$rdir" ] && [ -n "$receipt" ] || die "usage: release_scan.sh attest --release-dir DIR --receipt FILE --repo OWNER/NAME --attestation-id ID [--gh BIN]"
    [ -n "$repo" ] && [ -n "$id" ] || die "missing repository or attestation id"
    release_assets "$rdir"
    while IFS= read -r line; do
        name=${line#*  }
        out=$("$gh" attestation verify "$RDIR/$name" --repo "$repo" 2>&1) || die "attestation did not verify for $name: $out"
    done <<EOF
$ASSETS
EOF
    receipt_lines verified
    write_receipt "$receipt" "Provider: GitHub Artifact Attestations
${BODY}Attestation: $id
"
}

cmd_verify() {
    [ "$#" -ge 1 ] || die "usage: release_scan.sh verify yarax|attestation --release-dir DIR --receipt FILE --shimmy-release BIN"
    kind=$1
    shift
    case "$kind" in yarax | attestation) ;; *) die "receipt kind is yarax or attestation" ;; esac
    rdir="" receipt="" tool=""
    while [ "$#" -gt 0 ]; do
        need_value "$@"
        case "$1" in
            --release-dir) rdir=$2 ;;
            --receipt) receipt=$2 ;;
            --shimmy-release) tool=$2 ;;
            *) die "unknown option: $1" ;;
        esac
        shift 2
    done
    [ -n "$rdir" ] && [ -n "$receipt" ] && [ -n "$tool" ] || die "usage: release_scan.sh verify yarax|attestation --release-dir DIR --receipt FILE --shimmy-release BIN"
    [ -f "$receipt" ] || die "missing $kind receipt $receipt"
    release_assets "$rdir"
    set -- verify "$kind" "$receipt"
    while IFS= read -r line; do
        set -- "$@" "$RDIR/${line#*  }"
    done <<EOF
$ASSETS
EOF
    "$tool" "$@" || die "the $kind receipt is refused"
}

[ "$#" -ge 1 ] || die "usage: release_scan.sh assets|scan|attest|verify ..."
sub=$1
shift
case "$sub" in
    assets)
        [ "$#" -eq 2 ] && [ "$1" = "--release-dir" ] || die "usage: release_scan.sh assets --release-dir DIR"
        release_assets "$2"
        printf '%s\n' "$ASSETS"
        ;;
    scan) cmd_scan "$@" ;;
    attest) cmd_attest "$@" ;;
    verify) cmd_verify "$@" ;;
    *) die "unknown command: $sub" ;;
esac
