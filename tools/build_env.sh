#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Stable compiler environment for every target, including custom original-unit steps.
# --source-view SOURCE BINARY names every source path argument through BINARY/.src, a link to SOURCE that
# cmake/ccache.cmake makes, so one compile command reads the same from every worktree and build directory.
# Accept new locale categories without carrying a platform-specific list.
unset LANGUAGE $(set | sed -n 's/^\(LC_[A-Za-z0-9_]*\)=.*/\1/p')
export LANG=en_US.UTF-8
if [ "${1:-}" = --source-view ]; then
    source_dir=$2
    binary_dir=$3
    shift 3
    for arg in "$@"; do
        shift
        case $arg in
            # A build directory inside the source tree already has the same relative paths in every worktree.
            "$binary_dir"/* | -I"$binary_dir"/*) ;;
            "$source_dir"/*) arg=$binary_dir/.src${arg#"$source_dir"} ;;
            -I"$source_dir" | -I"$source_dir"/*) arg=-I$binary_dir/.src${arg#-I"$source_dir"} ;;
        esac
        set -- "$@" "$arg"
    done
fi
exec "$@"
