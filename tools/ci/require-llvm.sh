#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The one pinned LLVM major every platform builds with: Linux, Windows and Android. Source it, or run it, to stop unless clang,
# clang++, ld.lld, llvm-ar and llvm-ranlib on PATH are all that release. tools/ci/install-llvm.sh installs it, CMakeLists.txt
# (RAGE_REQUIRED_CLANG_MAJOR) and CMakePresets.json name it, and tools/ci/test_release_workflow.sh checks they agree.
RAGE_LLVM_MAJOR=23
rage_require_llvm() {
    for rage_tool in clang clang++ ld.lld llvm-ar llvm-ranlib; do
        command -v "$rage_tool" > /dev/null 2>&1 || { echo "$rage_tool is not on PATH: run tools/ci/install-llvm.sh" >&2; return 1; }
        "$rage_tool" --version 2> /dev/null | grep -Eiq "(clang|lld|llvm|version) .*\\b${RAGE_LLVM_MAJOR}\\.[0-9]" ||
            { echo "$rage_tool is not LLVM $RAGE_LLVM_MAJOR: put /usr/lib/llvm-$RAGE_LLVM_MAJOR/bin first on PATH" >&2; return 1; }
    done
}
rage_require_llvm || exit 1
