#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The one apksigner sign and verify path for the MonkeyWars Android installer.
#
#   android_apk.sh sign APK KEYDIR    zipalign to 16 KiB pages, then apksigner sign with the key files in KEYDIR
#                                     (keystore.jks, alias, storepass, keypass, as tools/ci/android_signing.sh lays them)
#   android_apk.sh verify APK         zipalign check, apksigner verify with every signature scheme, then the signer
#                                     certificate subject and SHA-256 must equal tools/ci/android_cert.txt
#
# ANDROID_HOME names the SDK and BUILD_TOOLS_VERSION the build tools (default 35.0.0).
# ANDROID_APK_DENY, when set, is an extended regex the certificate subject must not match.
# ANDROID_APK_CERT overrides the expectation file, for the unit test only.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
CERT=${ANDROID_APK_CERT:-$HERE/android_cert.txt}
bt_version=${BUILD_TOOLS_VERSION:-35.0.0}

usage() {
    echo "usage: android_apk.sh sign APK KEYDIR | verify APK" >&2
    exit 2
}

fail() {
    printf 'android_apk: %s\n' "$*" >&2
    exit 1
}

tools() {
    [ -n "${ANDROID_HOME:-}" ] || fail "ANDROID_HOME is not set"
    bt=$ANDROID_HOME/build-tools/$bt_version
    [ -x "$bt/apksigner" ] || fail "missing $bt/apksigner"
    [ -x "$bt/zipalign" ] || fail "missing $bt/zipalign"
}

sign_apk() {
    apk=$1
    keydir=$2
    [ -f "$apk" ] || fail "missing $apk"
    for f in keystore.jks alias storepass keypass; do
        [ -s "$keydir/$f" ] || fail "missing $keydir/$f"
    done
    tools
    work=$(mktemp -d)
    trap 'rm -rf -- "$work"' EXIT
    "$bt/zipalign" -f -P 16 4 "$apk" "$work/aligned.apk"
    alias_name=$(cat "$keydir/alias")
    "$bt/apksigner" sign --ks "$keydir/keystore.jks" --ks-key-alias "$alias_name" \
        --ks-pass "file:$keydir/storepass" --key-pass "file:$keydir/keypass" \
        --out "$work/signed.apk" "$work/aligned.apk"
    mv -- "$work/signed.apk" "$apk"
}

want() {
    sed -n "s/^$1=//p" "$CERT" | head -n 1
}

verify_apk() {
    apk=$1
    [ -f "$apk" ] || fail "missing $apk"
    [ -f "$CERT" ] || fail "missing $CERT"
    want_subject=$(want subject)
    want_sha=$(want sha256 | tr -d ':[:space:]' | tr 'A-F' 'a-f')
    [ -n "$want_subject" ] && [ -n "$want_sha" ] || fail "$CERT needs a subject= and a sha256= line"
    tools
    "$bt/zipalign" -c -P 16 4 "$apk" || fail "$apk is not 16 KiB aligned"
    report=$("$bt/apksigner" verify --verbose --print-certs "$apk") || fail "apksigner refused $apk"
    printf '%s\n' "$report"
    printf '%s\n' "$report" | grep -Fq 'Verified using v2 scheme (APK Signature Scheme v2): true' ||
        fail "$apk has no valid v2 signature"
    [ "$(printf '%s\n' "$report" | grep -c '^Signer #[0-9]* certificate DN:')" -eq 1 ] ||
        fail "$apk must carry exactly one signer"
    got_subject=$(printf '%s\n' "$report" | sed -n 's/^Signer #1 certificate DN: //p')
    got_sha=$(printf '%s\n' "$report" | sed -n 's/^Signer #1 certificate SHA-256 digest: //p' | tr -d ':[:space:]' | tr 'A-F' 'a-f')
    [ "$got_subject" = "$want_subject" ] || fail "signer subject is '$got_subject', expected '$want_subject'"
    [ "$got_sha" = "$want_sha" ] || fail "signer SHA-256 is $got_sha, expected $want_sha"
    if [ -n "${ANDROID_APK_DENY:-}" ]; then
        denied=0
        printf '%s\n' "$got_subject" | grep -Eq -- "$ANDROID_APK_DENY" || denied=$?
        case $denied in
            0) fail "signer subject '$got_subject' matches the deny list" ;;
            1) ;;
            *) fail "ANDROID_APK_DENY is not a usable extended regex: $ANDROID_APK_DENY" ;;
        esac
    fi
    echo "android_apk: $apk is signed by $got_subject ($got_sha)"
}

[ "$#" -ge 2 ] || usage
cmd=$1
shift
case "$cmd" in
    sign)
        [ "$#" -eq 2 ] || usage
        sign_apk "$1" "$2"
        ;;
    verify)
        [ "$#" -eq 1 ] || usage
        verify_apk "$1"
        ;;
    *) usage ;;
esac
