#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for tools/ci/android_apk.sh with a fake build-tools seam (zipalign and apksigner that answer from files).
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
SCRIPT="$HERE/android_apk.sh"

tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

export ANDROID_HOME="$tmp/sdk"
bt="$ANDROID_HOME/build-tools/35.0.0"
mkdir -p "$bt"
cat > "$bt/zipalign" <<'EOF'
#!/bin/sh
set -eu
if [ "$1" = "-c" ]; then
    [ -z "${FAKE_UNALIGNED:-}" ]
    exit
fi
# zipalign -f -P 16 4 IN OUT
shift 4
cp -- "$1" "$2"
EOF
cat > "$bt/apksigner" <<'EOF'
#!/bin/sh
set -eu
case "$1" in
    sign)
        shift
        while [ "$#" -gt 1 ]; do
            case "$1" in
                --ks|--ks-key-alias|--ks-pass|--key-pass) printf '%s %s\n' "$1" "$2" >> "$FAKE_SIGN_LOG"; shift 2 ;;
                --out) out=$2; shift 2 ;;
                *) shift ;;
            esac
        done
        cp -- "$1" "$out"
        printf 'signed\n' >> "$out"
        ;;
    verify)
        [ -z "${FAKE_BAD_SIG:-}" ] || exit 1
        echo "Verifies"
        echo "Verified using v1 scheme (JAR signing): false"
        echo "Verified using v2 scheme (APK Signature Scheme v2): ${FAKE_V2:-true}"
        echo "Number of signers: 1"
        echo "Signer #1 certificate DN: ${FAKE_DN:-CN=MonkeyWars, O=MoAttic}"
        echo "Signer #1 certificate SHA-256 digest: ${FAKE_SHA:-655c0f1749dca288b1aff23f31c36b8f694f6935b3accf36492d9933b32dea62}"
        ;;
esac
EOF
chmod 755 "$bt/zipalign" "$bt/apksigner"

apk="$tmp/app.apk"
printf 'apk\n' > "$apk"
export FAKE_SIGN_LOG="$tmp/sign.log"
: > "$FAKE_SIGN_LOG"

# The expectation file is the one tracked beside the script and carries a subject and a SHA-256.
grep -Eq '^subject=.+' "$HERE/android_cert.txt"
grep -Eq '^sha256=([0-9A-F]{2}:){31}[0-9A-F]{2}$' "$HERE/android_cert.txt"

# verify accepts the expected signer, with the digest in either case and the DN from the tracked file.
sh "$SCRIPT" verify "$apk" >/dev/null
FAKE_SHA=655C0F1749DCA288B1AFF23F31C36B8F694F6935B3ACCF36492D9933B32DEA62 sh "$SCRIPT" verify "$apk" >/dev/null

refused() {
    if "$@" >/dev/null 2>"$tmp/err"; then
        echo "FAIL: android_apk accepted: $*" >&2
        exit 1
    fi
}
refused env FAKE_DN="CN=Test Key" sh "$SCRIPT" verify "$apk"
refused env FAKE_SHA=00 sh "$SCRIPT" verify "$apk"
refused env FAKE_V2=false sh "$SCRIPT" verify "$apk"
refused env FAKE_BAD_SIG=1 sh "$SCRIPT" verify "$apk"
refused env FAKE_UNALIGNED=1 sh "$SCRIPT" verify "$apk"
refused env ANDROID_APK_DENY='MoAttic' sh "$SCRIPT" verify "$apk"
refused sh "$SCRIPT" verify "$tmp/missing.apk"
refused env ANDROID_HOME="$tmp/none" sh "$SCRIPT" verify "$apk"

# sign aligns, then signs with the four key files, and refuses a key directory that lacks one.
key="$tmp/key"
mkdir -p "$key"
printf 'ks\n' > "$key/keystore.jks"
printf 'alias1' > "$key/alias"
printf 'pw1' > "$key/storepass"
printf 'pw2' > "$key/keypass"
sh "$SCRIPT" sign "$apk" "$key"
grep -Fq 'signed' "$apk"
grep -Fq -- "--ks $key/keystore.jks" "$FAKE_SIGN_LOG"
grep -Fq -- '--ks-key-alias alias1' "$FAKE_SIGN_LOG"
grep -Fq -- "--ks-pass file:$key/storepass" "$FAKE_SIGN_LOG"
grep -Fq -- "--key-pass file:$key/keypass" "$FAKE_SIGN_LOG"
# Passwords travel as file references, never as text on the command line.
if grep -Fq 'pw1' "$FAKE_SIGN_LOG"; then
    echo "FAIL: a password reached the command line" >&2
    exit 1
fi
rm -- "$key/keypass"
refused sh "$SCRIPT" sign "$apk" "$key"

refused sh "$SCRIPT"
refused sh "$SCRIPT" nonsense "$apk"

echo "test_android_apk: ok"
