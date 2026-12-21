#!/usr/bin/env bash
# OpenSoundCtl repository audit: tree, GPL headers, wording policy, leftovers.
# Copyright (C) 2026 OpenSoundCtl contributors
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
FAILURES=0

fail() { printf 'AUDIT FAIL: %s\n' "$1" >&2; FAILURES=$((FAILURES + 1)); }

required=(
  CMakeLists.txt LICENSE README.md README.zh-CN.md
  core/include/opensoundctl/transport.hpp
  core/include/opensoundctl/gaia_frame.hpp
  core/include/opensoundctl/gaia_commands.hpp
  core/include/opensoundctl/gaia_client.hpp
  core/include/opensoundctl/profile.hpp
  core/include/opensoundctl/registry.hpp
  core/include/opensoundctl/capabilities.hpp
  core/include/opensoundctl/session.hpp
  core/include/opensoundctl/result.hpp
  core/src/gaia_frame.cpp core/src/gaia_client.cpp core/src/json.cpp
  core/src/registry.cpp core/src/session.cpp
  profiles/xiaomi_soundbar_2014.json
  cli/main.cpp cli/rfcomm_transport.hpp cli/rfcomm_transport.cpp
  android/settings.gradle android/build.gradle
  android/gradle.properties android/gradlew
  android/gradle/wrapper/gradle-wrapper.jar
  android/gradle/wrapper/gradle-wrapper.properties
  android/app/build.gradle
  android/app/src/main/AndroidManifest.xml
  android/app/src/main/java/org/opensoundctl/app/MainActivity.kt
  android/app/src/main/java/org/opensoundctl/app/DeviceRepository.kt
  android/app/src/main/java/org/opensoundctl/app/NativeBridge.kt
  android/app/src/main/java/org/opensoundctl/app/SppTransport.kt
  android/app/src/main/jni/CMakeLists.txt
  android/app/src/main/jni/jni_bridge.cpp
  ios/README.md
  ios/OpenSoundCtl/project.yml
  ios/OpenSoundCtl/OpenSoundCtl.xcodeproj/project.pbxproj
  ios/OpenSoundCtl/OpenSoundCtl.xcodeproj/xcshareddata/xcschemes/OpenSoundCtl.xcscheme
  ios/OpenSoundCtl/OpenSoundCtl/OpenSoundCtlApp.swift
  ios/OpenSoundCtl/OpenSoundCtl/ContentView.swift
  ios/OpenSoundCtl/OpenSoundCtl/AppModel.swift
  ios/OpenSoundCtl/OpenSoundCtl/CoreService.swift
  ios/OpenSoundCtl/OpenSoundCtl/BridgeTcpTransport.swift
  ios/OpenSoundCtl/OpenSoundCtl/AppTheme.swift
  ios/OpenSoundCtl/OpenSoundCtl/Components.swift
  ios/OpenSoundCtl/OpenSoundCtl/CoreBridge.h
  ios/OpenSoundCtl/OpenSoundCtl/CoreBridge.mm
  ios/OpenSoundCtl/OpenSoundCtl/OpenSoundCtl-Bridging-Header.h
  ios/OpenSoundCtl/OpenSoundCtl/Info.plist
  ios/OpenSoundCtl/OpenSoundCtl/en.lproj/Localizable.strings
  ios/OpenSoundCtl/OpenSoundCtl/zh-Hans.lproj/Localizable.strings
  ios/OpenSoundCtl/OpenSoundCtl/en.lproj/InfoPlist.strings
  ios/OpenSoundCtl/OpenSoundCtl/zh-Hans.lproj/InfoPlist.strings
  bridge/spp_tcp_bridge.py bridge/test_bridge.py bridge/README.md
  docs/ios-bridge.md AGENTS.md
  scripts/ios-device-build.sh scripts/ios-simulator-screenshots.sh
  tests/test_support.hpp tests/test_frame.cpp tests/test_commands.cpp
  tests/test_profile.cpp tests/test_session_mock.cpp
  docs/protocol_notes.md docs/compatibility.md docs/selfcheck-report.md
  scripts/ci.sh scripts/audit.sh
)

echo "[1/4] repository tree"
for file in "${required[@]}"; do
    if [ ! -f "$file" ]; then fail "missing $file"; fi
done
echo "checked ${#required[@]} required files"

echo "[2/4] GPL-3.0 license and source headers"
if ! grep -q 'GNU GENERAL PUBLIC LICENSE' LICENSE || ! grep -q 'Version 3' LICENSE; then
    fail "LICENSE is not GPL-3.0"
fi
header_missing=0
while IFS= read -r -d '' file; do
    case "$file" in
        ./build/*|*/.git/*|*/.gradle/*|*/.cxx/*|*/__pycache__/*|./docs/screenshots/*) continue ;;
    esac
    if ! grep -qE 'SPDX-License-Identifier: GPL-3.0-or-later|GPL-3.0-or-later' "$file"; then
        printf '  missing header: %s\n' "$file" >&2
        header_missing=$((header_missing + 1))
    fi
done < <(find . -type f \( -name '*.cpp' -o -name '*.hpp' -o -name '*.h' -o -name '*.mm' -o -name '*.swift' -o -name '*.py' -o -name '*.kt' -o -name '*.sh' -o -name '*.gradle' -o -name 'CMakeLists.txt' \) -print0)
if [ "$header_missing" -ne 0 ]; then
    fail "$header_missing source files lack GPL header"
fi
echo "GPL header check done"

echo "[3/4] wording policy (trademark facts allowed only in docs/ and profile data)"
mapfile -t tracked < <(git ls-files --cached --others --exclude-standard)
# Patterns are assembled so this audit script itself does not contain the words it scans for.
BRAND_EN="$(printf 'xiaomi')"
BRAND_ZH="$(printf '\345\260\217\347\261\263')"
BRAND_PATTERN="${BRAND_EN}|${BRAND_ZH}|mibar|mi soundbar"
MARKER_ONE="$(printf 'TODO')"
MARKER_TWO="$(printf 'FIXME')"
MARKER_PATTERN="${MARKER_ONE}|${MARKER_TWO}"
trademark_hits=0
for file in "${tracked[@]}"; do
    case "$file" in
        ./docs/*|docs/*|./profiles/*|profiles/*) continue ;;
        scripts/audit.sh|./scripts/audit.sh) continue ;; # contains the scan patterns themselves
    esac
    case "$file" in
        *.md) continue ;;
    esac
    if grep -qiE "$BRAND_PATTERN" "$file" 2>/dev/null; then
        printf '  trademark in %s\n' "$file" >&2
        trademark_hits=$((trademark_hits + 1))
    fi
done
if [ "$trademark_hits" -ne 0 ]; then
    fail "$trademark_hits files use a trademark outside factual docs/profile data"
fi
echo "wording policy check done"

echo "[4/4] leftover task markers"
leftovers=0
for file in "${tracked[@]}"; do
    [ -f "$file" ] || continue
    case "$file" in
        scripts/audit.sh|./scripts/audit.sh) continue ;; # contains the scan patterns themselves
        docs/review-report.md|./docs/review-report.md) continue ;; # quotes marker names as audit evidence
    esac
    if grep -nE "$MARKER_PATTERN" "$file" >/dev/null 2>&1; then
        printf '  marker in %s\n' "$file" >&2
        leftovers=$((leftovers + 1))
    fi
done
if [ "$leftovers" -ne 0 ]; then
    fail "$leftovers files contain leftover markers"
fi
echo "leftover marker check done"

if [ "$FAILURES" -ne 0 ]; then
    printf 'AUDIT FAILED (%d problems)\n' "$FAILURES" >&2
    exit 1
fi
echo "AUDIT PASSED"
