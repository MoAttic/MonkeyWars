#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for tools/ci/android_signing.sh with a fake Secrets seam.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
SCRIPT="$HERE/android_signing.sh"

tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

fake="$tmp/fake-secrets"
cat > "$fake" <<'EOF'
#!/bin/sh
set -eu
[ "$1" = "Secret" ] && [ "$2" = "Plaintext" ] && [ "$3" = "Describe" ]
shift 3
subject=""
while [ "$#" -gt 0 ]; do
    case "$1" in
        --Subject) subject=$2; shift 2 ;;
        *) shift ;;
    esac
done
entry=$(printf '%s' "$FAKE_SECRETS" | jq -r --arg s "$subject" '.[$s] // "SecretMissing"')
case "$entry" in
    SecretMissing)
        jq -n '{Metadata:{Result:"Error"},Response:{Error:{Code:"SecretMissing"}}}'
        exit 1
        ;;
    refuse:*)
        code=${entry#refuse:}
        jq -n --arg c "$code" '{Metadata:{Result:"Error"},Response:{Error:{Code:$c}}}'
        exit 1
        ;;
    *)
        jq -n --arg v "$entry" '{Metadata:{Result:"Success"},Response:{Revision:1,Value:$v}}'
        exit 0
        ;;
esac
EOF
chmod 755 "$fake"

keystore_bin="$tmp/keystore.bin"
printf '\376\355\376\355fake-jks-bytes' > "$keystore_bin"
ks_b64=$(base64 < "$keystore_bin" | tr -d '\r\n')

FULL_JSON=$(jq -n --arg ks "$ks_b64" '{
    "mo/MonkeyWars/AndroidReleaseKeystoreToken": $ks,
    "mo/MonkeyWars/AndroidReleaseKeyAliasToken": "release-alias",
    "mo/MonkeyWars/AndroidReleaseStorePassToken": "store-secret-value\n",
    "mo/MonkeyWars/AndroidReleaseKeyPassToken": "key-secret-value"
}')

fresh_keydir() {
    rm -rf -- "$tmp/key"
    mkdir -p "$tmp/key"
    chmod 700 "$tmp/key"
}

assert_empty_dir() {
    [ -z "$(ls -A "$1")" ] || { echo "FAIL: expected empty dir $1" >&2; exit 1; }
}

# 1. Refuses when CI_ANDROID_SECRETS is unset.
fresh_keydir
rc=0
err=$(env -u CI_ANDROID_SECRETS sh "$SCRIPT" fetch "$tmp/key" 2>&1) || rc=$?
[ "$rc" -eq 1 ] || { echo "FAIL: expected rc=1, got $rc" >&2; exit 1; }
printf '%s\n' "$err" | grep -q "CI_ANDROID_SECRETS"
assert_empty_dir "$tmp/key"

# 2. Fetch writes four 0600 files and prints no secret value.
fresh_keydir
out=$(CI_ANDROID_SECRETS="$fake" FAKE_SECRETS="$FULL_JSON" sh "$SCRIPT" fetch "$tmp/key" 2>&1)
cmp -s "$keystore_bin" "$tmp/key/keystore.jks"
[ "$(cat "$tmp/key/alias")" = "release-alias" ]
[ "$(cat "$tmp/key/storepass")" = "store-secret-value" ]
[ "$(cat "$tmp/key/keypass")" = "key-secret-value" ]
for f in keystore.jks alias storepass keypass; do
    mode=$(stat -c '%a' "$tmp/key/$f")
    [ "$mode" = "600" ] || { echo "FAIL: $f mode $mode != 600" >&2; exit 1; }
done
for secret in "$ks_b64" "release-alias" "store-secret-value" "key-secret-value"; do
    if printf '%s' "$out" | grep -Fq "$secret"; then
        echo "FAIL: secret leaked in output" >&2
        exit 1
    fi
done

# 3. All subjects missing exits 3 and leaves directory empty.
fresh_keydir
rc=0
CI_ANDROID_SECRETS="$fake" FAKE_SECRETS='{}' sh "$SCRIPT" fetch "$tmp/key" >/dev/null 2>&1 || rc=$?
[ "$rc" -eq 3 ] || { echo "FAIL: expected rc=3, got $rc" >&2; exit 1; }
assert_empty_dir "$tmp/key"

# 4. Partial key is an error and clears written files.
fresh_keydir
partial=$(printf '%s' "$FULL_JSON" | jq 'del(."mo/MonkeyWars/AndroidReleaseKeyPassToken")')
rc=0
err=$(CI_ANDROID_SECRETS="$fake" FAKE_SECRETS="$partial" sh "$SCRIPT" fetch "$tmp/key" 2>&1) || rc=$?
[ "$rc" -eq 1 ] || { echo "FAIL: expected rc=1 for partial key, got $rc" >&2; exit 1; }
printf '%s\n' "$err" | grep -q "AndroidReleaseKeyPassToken"
assert_empty_dir "$tmp/key"

# 5. Locked vault is an error (rc=1), never absence (rc=3).
fresh_keydir
locked=$(jq -n '{
    "mo/MonkeyWars/AndroidReleaseKeystoreToken": "refuse:VaultLocked",
    "mo/MonkeyWars/AndroidReleaseKeyAliasToken": "refuse:VaultLocked",
    "mo/MonkeyWars/AndroidReleaseStorePassToken": "refuse:VaultLocked",
    "mo/MonkeyWars/AndroidReleaseKeyPassToken": "refuse:VaultLocked"
}')
rc=0
err=$(CI_ANDROID_SECRETS="$fake" FAKE_SECRETS="$locked" sh "$SCRIPT" fetch "$tmp/key" 2>&1) || rc=$?
[ "$rc" -eq 1 ] || { echo "FAIL: expected rc=1 for locked vault, got $rc" >&2; exit 1; }
printf '%s\n' "$err" | grep -q "VaultLocked"
assert_empty_dir "$tmp/key"

# 6. Refusal mid-fetch clears already-written files.
fresh_keydir
mid=$(printf '%s' "$FULL_JSON" | jq '."mo/MonkeyWars/AndroidReleaseStorePassToken" = "refuse:VaultUnavailable"')
rc=0
CI_ANDROID_SECRETS="$fake" FAKE_SECRETS="$mid" sh "$SCRIPT" fetch "$tmp/key" >/dev/null 2>&1 || rc=$?
[ "$rc" -eq 1 ]
assert_empty_dir "$tmp/key"

# 7. Open directory mode (0755) is refused.
fresh_keydir
chmod 755 "$tmp/key"
rc=0
err=$(CI_ANDROID_SECRETS="$fake" FAKE_SECRETS="$FULL_JSON" sh "$SCRIPT" fetch "$tmp/key" 2>&1) || rc=$?
[ "$rc" -eq 1 ]
printf '%s\n' "$err" | grep -q "0700"

# 8. Wipe overwrites with zeros and deletes files and directory.
fresh_keydir
CI_ANDROID_SECRETS="$fake" FAKE_SECRETS="$FULL_JSON" sh "$SCRIPT" fetch "$tmp/key"
# Keep an open fd to keystore.jks to verify zeroing before unlink.
exec 3< "$tmp/key/keystore.jks"
sh "$SCRIPT" wipe "$tmp/key"
[ ! -e "$tmp/key" ]
nz=$(tr -d '\000' <&3 | wc -c | tr -d '[:space:]')
exec 3<&-
[ "$nz" -eq 0 ] || { echo "FAIL: wiped inode still had non-zero bytes" >&2; exit 1; }

# 9. Wipe of missing directory succeeds.
sh "$SCRIPT" wipe "$tmp/key"

# 10. A value that is only a line end is refused, not written as an empty file.
fresh_keydir
blank=$(printf '%s' "$FULL_JSON" | jq '."mo/MonkeyWars/AndroidReleaseStorePassToken" = "\r\n"')
rc=0
CI_ANDROID_SECRETS="$fake" FAKE_SECRETS="$blank" sh "$SCRIPT" fetch "$tmp/key" >/dev/null 2>&1 || rc=$?
[ "$rc" -eq 1 ] || { echo "FAIL: expected rc=1 for a blank password, got $rc" >&2; exit 1; }
assert_empty_dir "$tmp/key"

# 11. Wipe zeroes a read only file too.
fresh_keydir
printf 'secret' > "$tmp/key/storepass"
chmod 400 "$tmp/key/storepass"
exec 3< "$tmp/key/storepass"
sh "$SCRIPT" wipe "$tmp/key"
nz=$(tr -d '\000' <&3 | wc -c | tr -d '[:space:]')
exec 3<&-
[ "$nz" -eq 0 ] || { echo "FAIL: a read only file was removed without being zeroed" >&2; exit 1; }

echo "test_android_signing: ok"
