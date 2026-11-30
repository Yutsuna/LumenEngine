#!/usr/bin/env bash
set -euo pipefail

readonly REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
readonly NATIVE_FILE="$REPO_ROOT/Scripts/Meson/Native.ini"

function InvokeMeson()
{
    local BuildDir="$REPO_ROOT/$1"
    local BuildType="$2"
    local Sanitize="$3"
    local EnableBenchmarking=$([ "$BuildType" = "release" ] && echo true || echo false)

    local MesonArgs=(
        setup "$BuildDir"
        "--buildtype=$BuildType"
        "-Denable_testing=true"
	"-Denable_benchmarking=$EnableBenchmarking"
        "--native-file=$NATIVE_FILE"
    )

    if [[ -f "$BuildDir/build.ninja" ]]; then
        MesonArgs+=(--reconfigure)
    fi

    if [[ -n "$Sanitize" ]]; then
        MesonArgs+=("-Db_sanitize=$Sanitize")
    fi

    meson "${MesonArgs[@]}" &>/dev/null &
}

WhereToBuild="${1:-$REPO_ROOT}"

Pids=()

InvokeMeson "$WhereToBuild/Build"         "debug"   "address,undefined"
Pids+=("$!")

InvokeMeson "$WhereToBuild/Build-TSAN"    "debug"   "thread"
Pids+=("$!")

InvokeMeson "$WhereToBuild/Build-Release" "release" ""
Pids+=("$!")

Status=0
for Pid in "${Pids[@]}"; do
    wait "$Pid" || Status=1
done

exit "$Status"
