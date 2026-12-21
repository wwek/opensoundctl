#!/usr/bin/env bash
# OpenSoundCtl - full local acceptance run.
# Copyright (C) 2026 OpenSoundCtl contributors
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
LOG_DIR="${TMPDIR:-/tmp}/opensoundctl-ci"
mkdir -p "$LOG_DIR"

step() { printf '\n===== %s =====\n' "$1"; }

step "1/6 CMake configure and build (warnings are errors for this project)"
cmake -S . -B build > "$LOG_DIR/cmake.log" 2>&1
cmake --build build -j"$(nproc)" 2>&1 | tee "$LOG_DIR/build.log"
if grep -qi 'warning:' "$LOG_DIR/build.log"; then
    echo "CI FAILED: compiler emitted warnings" >&2
    grep -i 'warning:' "$LOG_DIR/build.log" >&2
    exit 1
fi
echo "build: 0 errors, 0 warnings"

step "2/6 ctest"
ctest --test-dir build --output-on-failure 2>&1 | tee "$LOG_DIR/ctest.log"

step "3/6 CLI smoke: no Bluetooth environment must print a clear error and exit 2"
set +e
CLI_OUTPUT="$(./build/osctl list 2>&1)"
CLI_RC=$?
set -e
printf '%s\n' "$CLI_OUTPUT" | tee "$LOG_DIR/cli.log"
if [ "$CLI_RC" -ne 2 ]; then
    echo "CI FAILED: osctl list returned $CLI_RC (expected 2)" >&2
    exit 1
fi
if ! printf '%s' "$CLI_OUTPUT" | grep -qi 'bluetooth'; then
    echo "CI FAILED: osctl list error message is not clear" >&2
    exit 1
fi
echo "cli: exit=2 with clear message"

step "4/6 Android assembleDebug (no instrumented tests: no device attached)"
if [ -z "${JAVA_HOME:-}" ] || [ ! -x "$JAVA_HOME/bin/java" ]; then
    if [ -x /usr/lib/jvm/java-17-openjdk-amd64/bin/java ]; then
        export JAVA_HOME=/usr/lib/jvm/java-17-openjdk-amd64
    fi
fi
if [ -z "${ANDROID_HOME:-}" ] && [ -d "$HOME/Android/Sdk" ]; then
    export ANDROID_HOME="$HOME/Android/Sdk"
fi
if [ ! -f android/local.properties ] && [ -n "${ANDROID_HOME:-}" ]; then
    printf 'sdk.dir=%s\n' "$ANDROID_HOME" > android/local.properties
fi
(
    cd android
    ./gradlew assembleDebug --no-daemon 2>&1
) | tee "$LOG_DIR/android.log"
echo "android: assembleDebug completed"

step "5/6 bridge protocol tests (stdlib only)"
python3 bridge/test_bridge.py -v 2>&1 | tee "$LOG_DIR/bridge.log"

step "6/6 repository audit"
./scripts/audit.sh 2>&1 | tee "$LOG_DIR/audit.log"

echo
echo "ALL CI STEPS PASSED"
