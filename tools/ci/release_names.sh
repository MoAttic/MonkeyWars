#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Hosted release names of MonkeyWars under Playbook Releases.
#
# Tags: vMAJOR.MINOR.PATCH and vMAJOR.MINOR.PATCH-CHANNEL.N publish with Prerelease false. nightly and nightly-YYYYMMDD
# publish with Prerelease true, so a nightly never becomes the latest release.
# The title is the product and the tag without its v. Assets are <Product>-<Version>-<Platform>-<Arch>.<Extension>.
# Portable: windows-x64.zip, linux-x86_64.tar.gz, linux-x86_64.AppImage, android-universal.apk.
# Standalone Shimmy setup: windows-x86_64.exe and linux-x86_64.run. A release may carry both kinds.
#
# Usage:
#   release_names.sh version TAG
#   release_names.sh prerelease TAG
#   release_names.sh title TAG
#   release_names.sh check-set VERSION NAME...
set -eu

PRODUCT="MonkeyWars"

usage() {
    echo "usage: release_names.sh version|prerelease|title TAG | check-set VERSION NAME..." >&2
    exit 2
}

parse_tag() {
    tag=$1
    awk -v tag="$tag" '
    function is_leap(y) {
        return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0)
    }
    function valid_date(s,    y, m, d, dim) {
        if (s !~ /^[0-9]{8}$/) return 0
        y = substr(s, 1, 4) + 0
        m = substr(s, 5, 2) + 0
        d = substr(s, 7, 2) + 0
        if (y < 1 || m < 1 || m > 12 || d < 1) return 0
        split("31 28 31 30 31 30 31 31 30 31 30 31", dim, " ")
        if (m == 2 && is_leap(y)) dim[2] = 29
        return d <= dim[m]
    }
    BEGIN {
        num = "(0|[1-9][0-9]*)"
        if (tag ~ ("^v" num "\\." num "\\." num "$")) {
            printf "%s\tfalse\n", substr(tag, 2)
            exit 0
        }
        if (tag ~ ("^v" num "\\." num "\\." num "-[a-z]+\\.[1-9][0-9]*$")) {
            printf "%s\tfalse\n", substr(tag, 2)
            exit 0
        }
        if (tag == "nightly") {
            printf "%s\ttrue\n", tag
            exit 0
        }
        if (tag ~ /^nightly-[0-9]{8}$/) {
            if (!valid_date(substr(tag, 9, 8))) {
                printf "release_names: release tag \047%s\047 names no real date\n", tag > "/dev/stderr"
                exit 2
            }
            printf "%s\ttrue\n", tag
            exit 0
        }
        printf "release_names: \047%s\047 is not a release tag: use vMAJOR.MINOR.PATCH, vMAJOR.MINOR.PATCH-CHANNEL.N, nightly or nightly-YYYYMMDD\n", tag > "/dev/stderr"
        exit 2
    }'
}

check_set() {
    version=$1
    shift
    if [ "$#" -eq 0 ]; then
        echo "release_names: the linux installer is missing, nothing is published" >&2
        exit 2
    fi
    # awk runs outside a pipeline into sort, which would replace the exit status of a refusal with its own.
    names=$(printf '%s\n' "$@" | LC_ALL=C sort)
    rows=$(printf '%s\n' "$names" | awk -v product="$PRODUCT" -v want_ver="$version" '
    function allowed(platform, arch, ext) {
        if (platform == "linux") {
            return (arch == "x86_64" || arch == "x64" || arch == "x86" || arch == "i386" || arch == "i686" || arch == "arm64" || arch == "armv7") && (ext == "run" || ext == "AppImage" || ext == "tar.gz" || ext == "zip")
        }
        if (platform == "windows") {
            return (arch == "x86_64" || arch == "x64" || arch == "x86" || arch == "i386" || arch == "i686" || arch == "arm64") && (ext == "exe" || ext == "msi" || ext == "zip")
        }
        if (platform == "android") {
            return (arch == "universal" || arch == "arm64" || arch == "armv7" || arch == "x86_64" || arch == "x86") && (ext == "apk")
        }
        return 0
    }
    {
        name = $0
        prefix = product "-"
        if (index(name, prefix) != 1) {
            printf "release_names: %s is not a %s-<Version>-<Platform>-<Arch>.<Extension> asset\n", name, product > "/dev/stderr"
            exit 2
        }
        rest = substr(name, length(prefix) + 1)
        if (length(rest) > 7 && substr(rest, length(rest) - 6) == ".tar.gz") {
            ext = "tar.gz"
            stem = substr(rest, 1, length(rest) - 7)
        } else {
            dot = 0
            for (i = length(rest); i >= 1; i--) {
                if (substr(rest, i, 1) == ".") {
                    dot = i
                    break
                }
            }
            if (dot == 0) {
                printf "release_names: %s is not a %s-<Version>-<Platform>-<Arch>.<Extension> asset\n", name, product > "/dev/stderr"
                exit 2
            }
            ext = substr(rest, dot + 1)
            stem = substr(rest, 1, dot - 1)
            if (ext !~ /^[A-Za-z]+$/) {
                printf "release_names: %s is not a %s-<Version>-<Platform>-<Arch>.<Extension> asset\n", name, product > "/dev/stderr"
                exit 2
            }
        }
        d2 = 0
        for (i = length(stem); i >= 1; i--) {
            if (substr(stem, i, 1) == "-") {
                d2 = i
                break
            }
        }
        if (d2 == 0) {
            printf "release_names: %s is not a %s-<Version>-<Platform>-<Arch>.<Extension> asset\n", name, product > "/dev/stderr"
            exit 2
        }
        arch = substr(stem, d2 + 1)
        head = substr(stem, 1, d2 - 1)
        d1 = 0
        for (i = length(head); i >= 1; i--) {
            if (substr(head, i, 1) == "-") {
                d1 = i
                break
            }
        }
        if (d1 == 0) {
            printf "release_names: %s is not a %s-<Version>-<Platform>-<Arch>.<Extension> asset\n", name, product > "/dev/stderr"
            exit 2
        }
        platform = substr(head, d1 + 1)
        ver = substr(head, 1, d1 - 1)
        if (ver == "" || arch !~ /^[a-z0-9_]+$/ || (platform != "linux" && platform != "windows" && platform != "android")) {
            printf "release_names: %s is not a %s-<Version>-<Platform>-<Arch>.<Extension> asset\n", name, product > "/dev/stderr"
            exit 2
        }
        if (!allowed(platform, arch, ext)) {
            printf "release_names: %s has an arch or extension %s does not allow\n", name, platform > "/dev/stderr"
            exit 2
        }
        if (ver != want_ver) {
            printf "release_names: %s is not version %s\n", name, want_ver > "/dev/stderr"
            exit 2
        }
        norm_arch = (arch == "x64" ? "x86_64" : ((arch == "i386" || arch == "i686") ? "x86" : arch))
        key = platform "\t" norm_arch
        # One asset per slot. A slot is the portable tarball, the AppImage, the portable zip, the standalone setup
        # (.run, .exe or .msi) or the apk, so the portable archives and the standalone setup of a system ship together.
        slot = (ext == "run" || ext == "exe" || ext == "msi") ? "standalone" : ext
        if ((key SUBSEP slot) in seen) {
            printf "release_names: two %s %s %s assets at version %s\n", platform, norm_arch, slot, want_ver > "/dev/stderr"
            exit 2
        }
        seen[key, slot] = 1
        keys[key] = 1
        plat_of[key] = platform
        has_plat[platform] = 1
        out[++n] = platform "\t" arch "\t" name
    }
    END {
        # The AppImage falls back to its tarball when it cannot unpack, so it never ships without one.
        for (k in keys) {
            if (plat_of[k] == "linux" && ((k SUBSEP "AppImage") in seen) && !((k SUBSEP "tar.gz") in seen)) {
                printf "release_names: the linux AppImage needs its tar.gz beside it\n" > "/dev/stderr"
                exit 2
            }
        }
        req[1] = "linux"; req[2] = "windows"; req[3] = "android"
        for (i = 1; i <= 3; i++) {
            if (!(req[i] in has_plat)) {
                printf "release_names: the %s installer is missing, nothing is published\n", req[i] > "/dev/stderr"
                exit 2
            }
        }
        for (i = 1; i <= n; i++) {
            print out[i]
        }
    }') || exit 2
    printf '%s\n' "$rows" | LC_ALL=C sort
}

[ "$#" -ge 2 ] || usage
cmd=$1
shift
case "$cmd" in
    version)
        [ "$#" -eq 1 ] || usage
        parsed=$(parse_tag "$1")
        printf '%s\n' "${parsed%%	*}"
        ;;
    prerelease)
        [ "$#" -eq 1 ] || usage
        parsed=$(parse_tag "$1")
        printf '%s\n' "${parsed#*	}"
        ;;
    title)
        [ "$#" -eq 1 ] || usage
        parsed=$(parse_tag "$1")
        printf '%s %s\n' "$PRODUCT" "${parsed%%	*}"
        ;;
    check-set)
        [ "$#" -ge 1 ] || usage
        check_set "$@"
        ;;
    *)
        usage
        ;;
esac
