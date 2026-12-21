#!/usr/bin/env bash
# OpenSoundCtl - open source Bluetooth audio peripheral control.
# Copyright (C) 2026 OpenSoundCtl contributors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Build for the iOS Simulator and capture the UI screenshot set from
# docs/screenshots/ios/. Uses DEBUG-only launch arguments to open each state.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

PROJECT="ios/OpenSoundCtl/OpenSoundCtl.xcodeproj"
SCHEME="OpenSoundCtl"
BUNDLE_ID="com.iamle.opensoundctl"
DERIVED="build/ios-sim"
OUT_DIR="docs/screenshots/ios"
DEVICE_NAME="${OSC_SIM_DEVICE:-iPhone 17}"

if ! command -v xcodebuild >/dev/null 2>&1; then
    echo "ios-simulator-screenshots: xcodebuild not found; run on macOS" >&2
    exit 1
fi

mkdir -p "$OUT_DIR"

SIM_UDID="$(xcrun simctl list devices available | awk -v name="$DEVICE_NAME" '
    $0 ~ ("^    " name " \\(") { gsub(/[()]/, "", $0); print $(NF-1); exit }
')"
if [ -z "$SIM_UDID" ]; then
    echo "ios-simulator-screenshots: simulator '$DEVICE_NAME' not found" >&2
    exit 1
fi
echo "using simulator $DEVICE_NAME ($SIM_UDID)"

xcrun simctl boot "$SIM_UDID" >/dev/null 2>&1 || true
xcrun simctl bootstatus "$SIM_UDID" -b
xcrun simctl ui "$SIM_UDID" appearance dark

xcodebuild \
    -project "$PROJECT" \
    -scheme "$SCHEME" \
    -configuration Debug \
    -destination "platform=iOS Simulator,id=$SIM_UDID" \
    -derivedDataPath "$DERIVED" \
    build

APP_PATH="$DERIVED/Build/Products/Debug-iphonesimulator/OpenSoundCtl.app"
xcrun simctl install "$SIM_UDID" "$APP_PATH"

shoot() {
    local name="$1"
    shift
    xcrun simctl terminate "$SIM_UDID" "$BUNDLE_ID" >/dev/null 2>&1 || true
    xcrun simctl launch "$SIM_UDID" "$BUNDLE_ID" "$@" >/dev/null
    sleep 3
    xcrun simctl io "$SIM_UDID" screenshot "$OUT_DIR/$name.png"
    echo "saved $OUT_DIR/$name.png"
}

shoot connect
shoot dashboard --demo
shoot eq-bass --demo --demo-eq-bass
shoot detail --demo --screen-detail

# Error path: simulate a fake bridge address, keep the failure Snackbar visible.
xcrun simctl terminate "$SIM_UDID" "$BUNDLE_ID" >/dev/null 2>&1 || true
xcrun simctl launch "$SIM_UDID" "$BUNDLE_ID" -OSCHost 127.0.0.1 -OSCPort 1 --auto-connect >/dev/null
sleep 2
xcrun simctl io "$SIM_UDID" screenshot "$OUT_DIR/connect-error.png"
echo "saved $OUT_DIR/connect-error.png"
