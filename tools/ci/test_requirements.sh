#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Checks that tools/ci/requirements.txt is valid and is the one source of the build packages: every apt-get install takes its
# list from tools/ci/requirements.sh, every role is used, every pin matches the file that builds with it, and no
# transitional or unused package comes back.
# Usage: sh tools/ci/test_requirements.sh
set -eu
cd "$(dirname "$0")/../.."
list=tools/ci/requirements.txt
helper=tools/ci/requirements.sh
ci=.github/workflows/ci.yml
release=.github/workflows/release.yml
wiki=.github/workflows/wiki.yml
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
fail=0
bad() { echo "requirements: $*" >&2; fail=1; }

# 1. The schema. The helper checks every line, so one good query proves the whole file.
sh "$helper" toolchain llvm > /dev/null || { echo "requirements: $list does not parse" >&2; exit 1; }
[ -z "$(tail -c 1 "$list")" ] || bad "$list: no line ending on the last line"

# 2. The helper refuses each malformed line, and prints nothing for it.
mkdir "$tmp/fake"
cp -- "$helper" "$tmp/fake/requirements.sh"
fake() { sh "$tmp/fake/requirements.sh" "$@" 2> "$tmp/err"; }
good='base toolchain llvm=23'
refuse_line() {
    printf '%s\nbase apt git\n%b\n' "$good" "$1" > "$tmp/fake/requirements.txt"
    if out=$(fake apt base); then bad "the helper accepts: $1"; fi
    [ -z "$out" ] || bad "the helper prints packages for a bad file: $1"
}
refuse_line 'base apt'
refuse_line 'base apt cmake extra'
refuse_line 'base pip cmake'
refuse_line 'Base apt cmake'
refuse_line 'base apt Cmake'
refuse_line 'base apt cmake:arm64'
refuse_line 'base apt git'
refuse_line 'base apt cmake\r'
refuse_line 'base\tapt cmake'
refuse_line 'base llvm lldb'
refuse_line 'base toolchain llvm'
refuse_line 'base toolchain llvm=24'
refuse_line 'base dep SDL3=https://example.com/SDL.git@main'
refuse_line 'base tool'
refuse_line 'base tool cmake,ninja'
refuse_line 'base module a/b'
refuse_line 'base module zlib\nbase module zlib'
printf 'base apt git\n' > "$tmp/fake/requirements.txt"
if fake apt base > /dev/null; then bad "the helper accepts a file with no LLVM pin"; fi
printf '# comment\n\n%s\nbase apt git # why\nmore apt git\nmore apt g++-x\nbase llvm clang\nbase llvm clang++\nbase llvm libclang-rt\nbase tool cmake\nbase module gtk+-3.0\n' \
    "$good" > "$tmp/fake/requirements.txt"
[ "$(fake apt base more | tr '\n' ' ')" = 'git g++-x ' ] || bad "the helper does not print each package once, in order"
[ "$(fake llvm base | tr '\n' ' ')" = 'clang-23 libclang-rt-23-dev ' ] || bad "the helper does not version the LLVM packages"
for args in 'apt none' 'apt base none' 'llvm more' 'toolchain none' 'dep none' 'apt' 'pip base' 'toolchain llvm llvm' 'tool base' 'module base'; do
    # shellcheck disable=SC2086
    if out=$(fake $args); then bad "the helper accepts: $args"; fi
    [ -z "$out" ] || bad "the helper prints packages for: $args"
done

# 3. Every apt-get install takes $packages from the helper. Two others are allowed: the first step of a workflow job, which
# runs before the checkout and repeats the bootstrap role, and the MonkeyWars deb under test.
bootstrap=$(sh "$helper" apt bootstrap | tr '\n' ' ')
installs() {
    awk '/^[[:space:]]*#/ { next }
        { line = line $0 }
        /\\$/ { sub(/\\$/, " ", line); next }
        { if (line ~ /(apt|apt-get|aptitude)( +-[^ ]+)* +install /) print line; line = "" }' "$1"
}
packages_of() {
    printf '%s\n' "$1" | sed 's/^.*install //; s/[;}].*$//; s/ *>.*$//' | tr -s ' ' '\n' | grep -v -e '^-' -e '^$' | tr '\n' ' '
}
git ls-files -co --exclude-standard -- '.github/*.yml' '*.sh' ci packaging |
    grep -v -E '^(tools/ci/test_|transcripts/)' | sort -u > "$tmp/files"
while IFS= read -r file; do
    [ -f "$file" ] || continue
    installs "$file" > "$tmp/installs"
    while IFS= read -r line; do
        names=$(packages_of "$line")
        case $names in
            '$packages ' | '$fetch_packages ') ;;
            '"$pkgs"/monkeywars_*_'*'.deb ') ;;
            "$bootstrap") case $file in .github/*) ;; *) bad "$file: inline package list: $names" ;; esac ;;
            *) bad "$file: inline package list: $names" ;;
        esac
    done < "$tmp/installs"
    if grep -Eq '(^|[^_])packages=' "$file" && grep -E '(^|_| )packages=' "$file" | grep -v -q 'packages=$(sh .*requirements\.sh"\{0,1\} '; then
        bad "$file: a package list that does not come from $helper"
    fi
done < "$tmp/files"
for wf in "$ci" "$release" "$wiki"; do
    jobs=$(grep -c '^    runs-on:' "$wf")
    first=$(grep -c "install -y --no-install-recommends ${bootstrap% }\$" "$wf" || true)
    [ "$jobs" = "$first" ] || bad "$wf: $jobs jobs but $first bootstrap installs"
done

# 4. Every role that is asked for exists, and every role of the file is asked for. "KIND ROLE" per line in each file.
asked() {
    grep -Eo 'requirements\.sh"? (apt|llvm)( [a-z][a-z0-9_-]*)+' "$@" | sed 's/^.*requirements\.sh"\{0,1\} //' |
        awk '{ for (i = 2; i <= NF; i++) print $1, $i }' | sort -u
}
{
    asked -h "$ci" "$release" "$wiki" tools/ci/install-llvm.sh tools/ci/install-smoke.sh
    echo 'apt bootstrap'
} | sort -u > "$tmp/asked"
awk '/^#/ || NF == 0 { next } $2 == "apt" || $2 == "llvm" { print $2, $1 }' "$list" | sort -u > "$tmp/roles"
stray=$(comm -23 "$tmp/asked" "$tmp/roles" | tr '\n' ',')
unused=$(comm -13 "$tmp/asked" "$tmp/roles" | tr '\n' ',')
[ -z "$stray" ] || bad "roles asked for but not listed: $stray"
[ -z "$unused" ] || bad "roles listed but never installed: $unused"
asked -h docs/Building.md | sort -u > "$tmp/docs"
[ -s "$tmp/docs" ] || bad "docs/Building.md does not install from $helper"
stray=$(comm -23 "$tmp/docs" "$tmp/roles" | tr '\n' ',')
[ -z "$stray" ] || bad "docs/Building.md names unknown roles: $stray"

# 5. What each job must and must not install, resolved through the helper.
job_packages() {
    awk -v j="  $2:" '$0 == j { on = 1; next } on && /^  [a-z][a-z0-9-]*:$/ { exit } on { print }' "$1" > "$tmp/job"
    for kind in apt llvm; do
        roles=$(asked -h "$tmp/job" | sed -n "s/^$kind //p" | tr '\n' ' ')
        # shellcheck disable=SC2086
        [ -z "$roles" ] || sh "$helper" "$kind" $roles
    done
}
has() { grep -qx -- "$2" "$tmp/$1" || bad "job $1 does not install $2 ($3)"; }
hasnt() { if grep -Eq -- "$2" "$tmp/$1"; then bad "job $1 installs $(grep -E -- "$2" "$tmp/$1" | tr '\n' ' ')($3)"; fi; }
job_packages "$ci" test > "$tmp/test"
for job in build-linux build-linux-i386 build-windows build-windows-x86 build-android-abi; do
    job_packages "$release" "$job" > "$tmp/$job"
done
grep -q 'find_program(GLSLANG_VALIDATOR glslangValidator REQUIRED)' cmake/shaders.cmake || bad "cmake/shaders.cmake no longer needs glslangValidator"
for job in test build-linux build-linux-i386 build-windows build-windows-x86; do
    has "$job" glslang-tools 'glslangValidator, cmake/shaders.cmake'
done
has test clang-tidy-23 'tools/ci/tidy_gate.c'
has test libclang-rt-23-dev 'tools/ci/sanitize-gate.sh'
has test mesa-vulkan-drivers 'the slice tests'
has test jq 'tools/ci/test_release_workflow.sh'
has build-linux-i386 xvfb 'the X11 dialog test'
has build-linux-i386 mesa-vulkan-drivers:i386 'the install tests'
for job in test build-linux build-linux-i386 build-windows; do
    has "$job" zlib1g-dev 'the ROM fixture tool, cmake/install.cmake'
done
for job in test build-linux; do
    hasnt "$job" ':i386$|-i386$|^lib32' '32-bit packages in a 64-bit build'
done

# 6. Cruft that must not return: transitional names, a second compiler and packages nothing calls.
for name in lsb-release pkg-config libfontconfig1-dev libgl1-mesa-dev gcc g++ gcc-multilib g++-multilib build-essential clang lld llvm time sudo; do
    if awk -v n="$name" '!/^#/ && $2 == "apt" && $3 == n { hit = 1 } END { exit !hit }' "$list"; then bad "$list: $name is cruft"; fi
done
# On a trixie host with package indexes, ask apt too: each name exists and is neither transitional nor essential.
codename=$(sed -n 's/^VERSION_CODENAME=//p' /etc/os-release 2> /dev/null || true)
if [ "$codename" = trixie ] && apt-cache show cmake > "$tmp/probe" 2> /dev/null && [ -s "$tmp/probe" ]; then
    awk '!/^#/ && $2 == "apt" { sub(/:i386$/, "", $3); print $3 }' "$list" | sort -u > "$tmp/names"
    # shellcheck disable=SC2046
    apt-cache show $(cat "$tmp/names") > "$tmp/show" 2> /dev/null || true
    awk 'FILENAME == ARGV[1] { want[$1] = 1; next }
        /^Package: / { name = $2; have[name] = 1 }
        /^Essential: yes/ { print name " is essential" }
        /^Description[^:]*: .*(transitional|dummy)/ { print name " is transitional" }
        END { for (n in want) if (!(n in have)) print n " is no Debian package" }' "$tmp/names" "$tmp/show" | sort -u > "$tmp/apt"
    while IFS= read -r line; do bad "$list: $line"; done < "$tmp/apt"
else
    echo "requirements: no trixie package index here, package names not looked up"
fi

# 7. The toolchain pins match every file that repeats them.
pin() { sh "$helper" toolchain "$1"; }
same() { grep -Fq -- "$2" "$1" || bad "$1: does not say $2, the pin of $list"; }
llvm=$(pin llvm)
same CMakeLists.txt "set(RAGE_REQUIRED_CLANG_MAJOR $llvm)"
same tools/ci/install-llvm.sh "version=$llvm"
same tools/ci/require-llvm.sh "RAGE_LLVM_MAJOR=$llvm"
same packaging/android/android_build.c "#define LLVM_MAJOR \"$llvm\""
same cmake/toolchains/android-ndk.cmake "set(RAGE_ANDROID_LLVM_MAJOR $llvm)"
ndk=$(pin android-ndk)
same packaging/android/android_build.c "#define NDK_REVISION \"$ndk\""
same cmake/toolchains/android-ndk.cmake "set(RAGE_ANDROID_NDK_REVISION $ndk)"
platform=$(pin android-platform)
tools=$(pin android-build-tools)
# one_version FILE PREFIX VERSION: every "PREFIX/x" or "PREFIX;x" of FILE names VERSION, and at least one does.
one_version() {
    grep -Eo "$2[;/][a-z]*-?[0-9][0-9.]*" "$1" | sed 's/^.*[;/]//' | sort -u > "$tmp/versions"
    [ "$(cat "$tmp/versions")" = "$3" ] || bad "$1: $2 is $(tr '\n' ' ' < "$tmp/versions")but $list pins $3"
}
for file in "$release" tools/ci/android.sh; do
    one_version "$file" ndk "$ndk"
    one_version "$file" platforms "$platform"
    one_version "$file" build-tools "$tools"
done
same "$release" "key: android-sdk-v1-p${platform#android-}-bt$tools-ndk$ndk"

# 8. The source pins match CMake, both ways. MoTech keeps its pin in two variables.
{
    sed -n 's/^ *rage_dep(\([A-Za-z][A-Za-z0-9_]*\) \(https:[^ ]*\) \([0-9a-f]*\).*/\1=\2@\3/p' \
        cmake/deps.cmake cmake/sdl3.cmake cmake/shaders.cmake cmake/install.cmake CMakeLists.txt
    url=$(sed -n 's/^set(MOTECH_GIT_URL "\([^"]*\)".*/\1/p' cmake/motech.cmake)
    tag=$(sed -n 's/^set(MOTECH_GIT_TAG "\([^"]*\)".*/\1/p' cmake/motech.cmake)
    echo "MoTech=$url@$tag"
} | sort > "$tmp/cmake-deps"
awk '!/^#/ && $2 == "dep" { print $3 }' "$list" | sort > "$tmp/list-deps"
cmp -s "$tmp/cmake-deps" "$tmp/list-deps" || {
    bad "$list and CMake pin different sources (< CMake, > list):"
    diff "$tmp/cmake-deps" "$tmp/list-deps" >&2 || true
}

[ "$fail" = 0 ] || exit 1
echo "requirements: ok"
