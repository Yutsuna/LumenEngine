#!/usr/bin/env bash
set -euo pipefail

readonly ENGINE_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
readonly REPO_ROOT="${LUMEN_REPO_ROOT:-$ENGINE_ROOT}"
readonly NATIVE_FILE="$ENGINE_ROOT/Scripts/Meson/Native.ini"

function InvokeMeson()
{
    local BuildPath="$WhereToBuild/$1"
    local BuildType="$2"
    local Sanitize="$3"
    local EnableBenchmarking=$([ "$BuildType" = "release" ] && echo true || echo false)

    local MesonArgs=(
        setup "$BuildPath" "$REPO_ROOT"
        "--buildtype=$BuildType"
        "--native-file=$NATIVE_FILE"
    )

    if [[ "$REPO_ROOT" == "$ENGINE_ROOT" ]]; then
        MesonArgs+=("-Denable_testing=true" "-Denable_benchmarking=$EnableBenchmarking")
    fi

    if [[ -f "$BuildPath/build.ninja" ]]; then
        MesonArgs+=(--reconfigure)
    fi

    if [[ -n "$Sanitize" ]]; then
        MesonArgs+=("-Db_sanitize=$Sanitize")
    fi

    meson "${MesonArgs[@]}" &>/dev/null &
}

WhereToBuild="${1:-.}"
if [[ "$WhereToBuild" != /* ]]; then
    WhereToBuild="$REPO_ROOT/$WhereToBuild"
fi

Pids=()

InvokeMeson "Build"         "debug"   "address,undefined"
Pids+=("$!")

InvokeMeson "Build-TSAN"    "debug"   "thread"
Pids+=("$!")

InvokeMeson "Build-Release" "release" ""
Pids+=("$!")

Status=0
for Pid in "${Pids[@]}"; do
    wait "$Pid" || Status=1
done

exit "$Status"
