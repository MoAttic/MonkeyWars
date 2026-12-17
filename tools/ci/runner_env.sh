#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Resolves the release job's host paths and tools from the environment the runner declares (MO_RUNNER_*).
# A repository variable (vars.MW_*, which the workflow passes in as MW_*) overrides its runner default when set.
# The tracked tree names no host path and no tool: every value comes from the runner or the repository variables.
#   MW_COMMANDS_DIR         MO_RUNNER_COMMANDS
#   MW_ADMISSION_CMD        MO_RUNNER_ADMISSION
#   MW_GITMASTER_CMD        MO_RUNNER_FORGE
#   MW_DEPOT_CMD            MO_RUNNER_DEPOT
#   MW_ANDROID_SECRETS_CMD  MO_RUNNER_SECRETS
#   MW_CCACHE_DIR           MO_RUNNER_BUILD_VOLUME/ccache
#   MW_DEPS_DIR             MO_RUNNER_BUILD_VOLUME/rage-deps
#   MW_ANDROID_HOME         MO_RUNNER_BUILD_VOLUME/android-sdk
#   MW_STREAMING_APPS_DIR   no runner default: unset, the deb ships no Streaming declaration
# Usage: . tools/ci/runner_env.sh
# Sourced by .gitea/workflows/release-publish.yaml. It exports every MW_* value and exits 2 naming the first one
# that resolves empty.

# runner_env_pick NAME DEFAULT SOURCE: keep NAME when set, else take DEFAULT, else exit 2 naming SOURCE.
runner_env_pick() {
    eval "runner_env_value=\${$1:-}"
    [ -n "$runner_env_value" ] || runner_env_value=$2
    if [ -z "$runner_env_value" ]; then
        echo "runner_env: $1 is empty: set vars.$1 or declare $3 in the runner environment" >&2
        exit 2
    fi
    eval "$1=\$runner_env_value"
    export "$1"
}

runner_env_volume=${MO_RUNNER_BUILD_VOLUME:-}
runner_env_pick MW_COMMANDS_DIR "${MO_RUNNER_COMMANDS:-}" MO_RUNNER_COMMANDS
runner_env_pick MW_ADMISSION_CMD "${MO_RUNNER_ADMISSION:-}" MO_RUNNER_ADMISSION
runner_env_pick MW_GITMASTER_CMD "${MO_RUNNER_FORGE:-}" MO_RUNNER_FORGE
runner_env_pick MW_DEPOT_CMD "${MO_RUNNER_DEPOT:-}" MO_RUNNER_DEPOT
runner_env_pick MW_ANDROID_SECRETS_CMD "${MO_RUNNER_SECRETS:-}" MO_RUNNER_SECRETS
runner_env_pick MW_CCACHE_DIR "${runner_env_volume:+$runner_env_volume/ccache}" MO_RUNNER_BUILD_VOLUME
runner_env_pick MW_DEPS_DIR "${runner_env_volume:+$runner_env_volume/rage-deps}" MO_RUNNER_BUILD_VOLUME
runner_env_pick MW_ANDROID_HOME "${runner_env_volume:+$runner_env_volume/android-sdk}" MO_RUNNER_BUILD_VOLUME
MW_STREAMING_APPS_DIR=${MW_STREAMING_APPS_DIR:-}
export MW_STREAMING_APPS_DIR
unset runner_env_value runner_env_volume
