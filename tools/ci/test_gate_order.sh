#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit test of the order of tools/ci/ci.sh: the real script over faked checks, cmake and ctest that write down each call. A
# faked finding of the lint, the guard or clang-tidy must end the gate before the full build.
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
# The settings of an outer gate would change what the script under test does.
unset CI_FULL CI_BASE CI_COMMITS CI_BUILD_DIR CI_SANITIZE_BUILD_DIR CI_FETCHCONTENT_DIR RAGE_DEPS_DIR RAGE_DEPS_OFFLINE

repo="$tmp/repo"
mkdir -p "$repo/tools/ci" "$repo/.githooks" "$tmp/bin"
cp -- "$HERE/ci.sh" "$repo/tools/ci/ci.sh"
# Each fake logs its call and fails when the call holds the text of $tmp/finding.
cat > "$tmp/bin/fake" <<EOF
#!/bin/sh
echo "\$*" >> "$tmp/calls"
case "\$*" in *"\$(cat "$tmp/finding")"*) exit 1 ;; esac
EOF
chmod +x "$tmp/bin/fake"
for name in cmake ctest; do
    printf '#!/bin/sh\nexec "%s" %s "$@"\n' "$tmp/bin/fake" "$name" > "$tmp/bin/$name"
    chmod +x "$tmp/bin/$name"
done
for name in format-check n64_gate test_runtime_overlay_lint runtime-overlay-lint test_wiki test_release_workflow \
    test_requirements test_runner_slice layer-audit unit-duration-gate tidy-gate sanitize-gate runner-slice; do
    printf '"%s" %s "$@"\n' "$tmp/bin/fake" "$name" > "$repo/tools/ci/$name.sh"
done
: > "$repo/tools/ci/require-llvm.sh"
: > "$repo/.githooks/commit-msg"
git -C "$repo" init -q -b main
git -C "$repo" config user.name mo
git -C "$repo" config user.email me@itsmo.me
git -C "$repo" add -A
git -C "$repo" commit -q -m base

die() { cat "$tmp/out" "$tmp/calls"; echo "FAIL: $1" >&2; exit 1; }
run() {
    printf '%s' "$1" > "$tmp/finding"
    : > "$tmp/calls"
    (cd "$repo" && PATH="$tmp/bin:$PATH" JOBS=1 sh tools/ci/ci.sh) > "$tmp/out" 2>&1
}
full_build='cmake --build build/ci-x86_64 --parallel 1'

# 1. A lint finding ends the gate before cmake runs at all.
if run format-check; then die "a lint finding passed"; fi
if grep -q '^cmake' "$tmp/calls"; then die "cmake ran after a lint finding"; fi

# 2. A guard finding and a clang-tidy finding end it before the full build.
for finding in '-R ^motech_guard$' tidy-gate; do
    if run "$finding"; then die "a finding of $finding passed"; fi
    if grep -qxF "$full_build" "$tmp/calls"; then die "the full build ran after a finding of $finding"; fi
done

# 3. With no finding every step runs, the cheap ones ahead of the full build.
run no-finding || die "a clean tree failed"
order=$(grep -nE "^(tidy-gate|$full_build\$|sanitize-gate|runner-slice)|-R \^motech_guard" "$tmp/calls" |
    sed -e 's/^[0-9]*://' -e 's/ .*//' | paste -sd' ' -)
[ "$order" = "ctest tidy-gate cmake sanitize-gate runner-slice" ] || die "wrong order: $order"
echo "gate-order: ok"
