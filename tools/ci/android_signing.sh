#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Fetch and wipe the Android release signing key for tools/ci/android.sh.
#
#   android_signing.sh fetch DIR   read the four release-key secrets through CI_ANDROID_SECRETS into DIR
#   android_signing.sh wipe DIR    overwrite every file in DIR with zeros, delete it, remove DIR
#
# Exit status of fetch: 0 key fetched, 3 Secrets holds none of the four subjects, 1 any error.
set -eu

EXIT_ABSENT=3

clear_dir() {
    dir=$1
    [ -d "$dir" ] || return 0
    for entry in "$dir"/* "$dir"/.[!.]* "$dir"/..?*; do
        [ -e "$entry" ] || [ -L "$entry" ] || continue
        if [ -f "$entry" ] && [ ! -L "$entry" ]; then
            chmod u+w -- "$entry"
            size=$(wc -c < "$entry" | tr -d '[:space:]')
            if [ "${size:-0}" -gt 0 ]; then
                dd if=/dev/zero of="$entry" bs=1 count="$size" conv=notrunc,fsync 2>/dev/null ||
                    dd if=/dev/zero of="$entry" bs=1 count="$size" conv=notrunc 2>/dev/null || true
            fi
        fi
        rm -f -- "$entry"
    done
}

wipe_dir() {
    dir=$1
    if [ -d "$dir" ]; then
        clear_dir "$dir"
        rmdir -- "$dir"
    fi
}

die_fetch() {
    dir=$1
    shift
    clear_dir "$dir"
    printf 'android_signing: %s\n' "$*" >&2
    exit 1
}

fetch_key() {
    dir=$1
    secrets_bin=$(printf '%s' "${CI_ANDROID_SECRETS:-}" | sed 's/^[[:space:]]*//;s/[[:space:]]*$//')
    if [ -z "$secrets_bin" ]; then
        echo "android_signing: CI_ANDROID_SECRETS names the Secrets tool and is unset" >&2
        exit 1
    fi
    if [ ! -d "$dir" ]; then
        printf 'android_signing: %s must be an existing directory with mode 0700\n' "$dir" >&2
        exit 1
    fi
    mode=$(stat -c '%04a' "$dir" 2>/dev/null || stat -f '%04Lp' "$dir" 2>/dev/null || echo "0777")
    case "$mode" in
        *00) ;;
        *)
            printf 'android_signing: %s must be an existing directory with mode 0700\n' "$dir" >&2
            exit 1
            ;;
    esac

    umask 077
    absent_count=0
    absent_list=""
    total_count=4

    for pair in \
        "keystore.jks:mo/MonkeyWars/AndroidReleaseKeystoreToken" \
        "alias:mo/MonkeyWars/AndroidReleaseKeyAliasToken" \
        "storepass:mo/MonkeyWars/AndroidReleaseStorePassToken" \
        "keypass:mo/MonkeyWars/AndroidReleaseKeyPassToken"; do
        name=${pair%%:*}
        subject=${pair#*:}
        payload=$("$secrets_bin" Secret Plaintext Describe --Subject "$subject" --output=json 2>/dev/null) || true
        if [ -z "$payload" ]; then
            die_fetch "$dir" "Secrets returned no readable answer for $subject"
        fi
        result=$(printf '%s' "$payload" | jq -er '.Metadata.Result // empty' 2>/dev/null) ||
            die_fetch "$dir" "Secrets returned no readable answer for $subject"
        if [ "$result" = "Success" ]; then
            has_val=$(printf '%s' "$payload" | jq -er '(.Response | type == "object") and (.Response.Value | type == "string") and (.Response.Value | length > 0)' 2>/dev/null) || has_val="false"
            if [ "$has_val" != "true" ]; then
                die_fetch "$dir" "Secrets returned an empty value for $subject"
            fi
            target="$dir/$name"
            if [ -e "$target" ] || [ -L "$target" ]; then
                die_fetch "$dir" "refusing to overwrite existing file $target"
            fi
            if [ "$name" = "keystore.jks" ]; then
                if ! printf '%s' "$payload" | jq -jr '.Response.Value' | base64 -d > "$target" 2>/dev/null; then
                    die_fetch "$dir" "$subject is not base64"
                fi
                if [ ! -s "$target" ]; then
                    die_fetch "$dir" "$subject decodes to nothing"
                fi
            else
                printf '%s' "$payload" | jq -jr '.Response.Value | sub("[\r\n]+$"; "")' > "$target"
                if [ ! -s "$target" ]; then
                    die_fetch "$dir" "Secrets returned an empty value for $subject"
                fi
            fi
            chmod 600 "$target"
        else
            code=$(printf '%s' "$payload" | jq -er '.Response.Error.Code // empty' 2>/dev/null) || code=""
            if [ "$code" = "SecretMissing" ]; then
                absent_count=$((absent_count + 1))
                if [ -z "$absent_list" ]; then
                    absent_list=$subject
                else
                    absent_list="$absent_list, $subject"
                fi
            else
                die_fetch "$dir" "Secrets refused $subject: ${code:-unknown refusal}"
            fi
        fi
    done

    if [ "$absent_count" -eq "$total_count" ]; then
        exit "$EXIT_ABSENT"
    fi
    if [ "$absent_count" -gt 0 ]; then
        die_fetch "$dir" "Secrets holds only part of the release key, missing: $absent_list"
    fi
}

if [ "$#" -ne 2 ]; then
    echo "usage: android_signing.sh fetch|wipe DIR" >&2
    exit 2
fi
case "$1" in
    fetch) fetch_key "$2" ;;
    wipe) wipe_dir "$2" ;;
    *)
        echo "usage: android_signing.sh fetch|wipe DIR" >&2
        exit 2
        ;;
esac
