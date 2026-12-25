#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
src=$(cd "$(dirname "$0")/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export GIT_AUTHOR_NAME=t GIT_COMMITTER_NAME=t GIT_AUTHOR_EMAIL=t@example.invalid GIT_COMMITTER_EMAIL=t@example.invalid
beta=1.0.0-beta.1
git init -q -b main "$tmp/repo"
cd "$tmp/repo"
commit() {
    echo change >>file
    git add file
    git commit -qm change
}
version() {
    cmake -DSOURCE="$PWD" -DVERSION="$1" -DOVERRIDE="$2" -DOUT="$tmp/out" -P "$src/cmake/package_version.cmake"
}
refuse() {
    if version "$beta" "" 2>"$tmp/errors"; then exit 1; fi
    tr '\n' ' ' <"$tmp/errors" | tr -s ' ' | grep -F "$1"
}
check() {
    version "$1" "$2"
    grep -Fx "version=$3" "$tmp/out"
    deb=$(sed -n 's/^deb=//p' "$tmp/out")
    test -n "$deb"
}
commit
# With no release tag in the history the count is every commit, and a tag on another line of history is not one of them.
check "$beta" "" "$beta+1.g$(git rev-parse --short=7 HEAD)"
git checkout -q --orphan other
commit
git tag v9.0.0
git checkout -q main
commit
check "$beta" "" "$beta+2.g$(git rev-parse --short=7 HEAD)"
git tag "v$beta"
i=0
previous=
for day in 02 01 03; do
    stamp="2026-12-$day"T10:00:00Z
    GIT_AUTHOR_DATE=$stamp GIT_COMMITTER_DATE=$stamp commit
    i=$((i+1))
    suffix="+$i.g$(git rev-parse --short=7 HEAD)"
    check "$beta" "" "$beta$suffix"
    test "$deb" = "1.0.0~beta.1$suffix"
    if test -n "$previous"; then dpkg --compare-versions "$previous" lt "$deb"; fi
    dpkg --compare-versions "$deb" lt 1.0.0
    previous=$deb
done
git clone -q --depth 1 "file://$PWD" "$tmp/shallow"
(cd "$tmp/shallow" && refuse 'shallow clone')
commit
git tag v1.0.0
for override in "" 1.0.0; do
    check "$beta" "$override" 1.0.0
    test "$deb" = 1.0.0
done
project=$(sed -n 's/^project([A-Za-z0-9_]* VERSION \([0-9.]*\).*/\1/p' "$src/CMakeLists.txt")
pre=$(sed -n 's/^set(RAGE_VERSION_PRERELEASE "\([^"]*\)").*/\1/p' "$src/CMakeLists.txt")
test -n "$project"
base=$project
if test -n "$pre"; then base=$project-$pre; fi
git init -q -b main "$tmp/stable"
cd "$tmp/stable"
commit
git tag "v$project"
check "$base" "" "$project"
release=$deb
commit
version "$base" ""
dpkg --compare-versions "$release" lt "$(sed -n 's/^deb=//p' "$tmp/out")"
