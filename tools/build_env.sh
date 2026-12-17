#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Stable compiler environment for every target, including custom original-unit steps.
# Accept new locale categories without carrying a platform-specific list.
unset LANGUAGE $(set | sed -n 's/^\(LC_[A-Za-z0-9_]*\)=.*/\1/p')
export LANG=en_US.UTF-8
exec "$@"
