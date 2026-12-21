#!/usr/bin/env bash
# OpenSoundCtl - open source Bluetooth audio peripheral control.
# Copyright (C) 2026 OpenSoundCtl contributors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Build, install and launch on a physical iPhone using automatic signing.
# Set OSC_DEVICE_ID / OSC_DEVELOPMENT_TEAM to override the defaults.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

DEVICE_ID="${OSC_DEVICE_ID:-00008140-00015DA6026B001C}"
BUNDLE_ID="com.iamle.opensoundctl"
PROJECT="ios/OpenSoundCtl/OpenSoundCtl.xcodeproj"
SCHEME="OpenSoundCtl"
DERIVED="build/ios-device"
APP_PATH="$DERIVED/Build/Products/Debug-iphoneos/OpenSoundCtl.app"

if ! command -v xcodebuild >/dev/null 2>&1; then
    echo "ios-device-build: xcodebuild not found; run this on a macOS host with Xcode" >&2
    exit 1
fi

# Pick the first Apple Development team from the login keychain unless given.
TEAM="${OSC_DEVELOPMENT_TEAM:-}"
if [ -z "$TEAM" ] && command -v security >/dev/null 2>&1; then
    TEAM="$(security find-identity -v -p codesigning 2>/dev/null |
        sed -n 's/.*Apple Development:.*(\([A-Z0-9]\{10\}\)).*/\1/p' | head -n 1 || true)"
fi

if [ -n "$TEAM" ]; then
    echo "ios-device-build: using development team $TEAM"
else
    echo "ios-device-build: no team detected; relying on project signing settings" >&2
fi

crash_count() {
    if ! command -v xcrun >/dev/null 2>&1; then
        echo 0
        return
    fi
    xcrun devicectl device info files --device "$DEVICE_ID" --domain systemCrashLogs 2>/dev/null |
        grep -c '\.ips' || true
}

echo "== before: systemCrashLogs .ips count =="
BEFORE_CRASHES="$(crash_count)"
echo "$BEFORE_CRASHES"

echo "== xcodebuild (device destination) =="
if [ -n "$TEAM" ]; then
    xcodebuild \
        -project "$PROJECT" \
        -scheme "$SCHEME" \
        -configuration Debug \
        -destination "platform=iOS,id=$DEVICE_ID" \
        -derivedDataPath "$DERIVED" \
        -allowProvisioningUpdates \
        "DEVELOPMENT_TEAM=$TEAM" \
        build
else
    xcodebuild \
        -project "$PROJECT" \
        -scheme "$SCHEME" \
        -configuration Debug \
        -destination "platform=iOS,id=$DEVICE_ID" \
        -derivedDataPath "$DERIVED" \
        -allowProvisioningUpdates \
        build
fi

echo "== install on device =="
xcrun devicectl device install app --device "$DEVICE_ID" "$APP_PATH"

echo "== launch app =="
xcrun devicectl device process launch --device "$DEVICE_ID" "$BUNDLE_ID" --terminate-existing

echo "== after: systemCrashLogs .ips count =="
AFTER_CRASHES="$(crash_count)"
echo "$AFTER_CRASHES"
if [ "$AFTER_CRASHES" -gt "$BEFORE_CRASHES" ]; then
    echo "ios-device-build: new crash log(s) detected ($BEFORE_CRASHES -> $AFTER_CRASHES)" >&2
    exit 1
fi
echo "ios-device-build: install/launch complete, no new crash logs"
