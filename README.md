<div align="center">
  <img src="docs/assets/icon.svg" width="108" alt="OpenSoundCtl icon"/>

# OpenSoundCtl

  <img src="docs/assets/badges/license-gpl3.svg" alt="license: GPL-3.0-or-later"/>
  <img src="docs/assets/badges/language-cpp20.svg" alt="language: C++20"/>
  <img src="docs/assets/badges/platform-android-linux.svg" alt="platform: Android · Linux CLI"/>
  <img src="docs/assets/badges/api-26plus.svg" alt="Android API: 26+"/>
  <img src="docs/assets/badges/status-v1.1.svg" alt="status: v1.1"/>

  <a href="README.md">English</a> | <a href="README.zh-CN.md">简体中文</a>
</div>

OpenSoundCtl is an open-source, cross-platform (C++20 core with zero platform API dependencies) settings and control utility for Bluetooth audio peripherals.
The first target device is the Xiaomi TV 2 / TV 3 soundbar (小米电视音响, 2014–2015; see [docs/compatibility.md](docs/compatibility.md)); its protocol is implemented neutrally from community-published material. Unaffiliated with the vendor; trademarks belong to their owners and are used only nominatively for compatibility description.
The project is a right-to-repair community effort — **not a revenue project** — and uses no hardware vendor trademarks for promotion.

- License: GPL-3.0-or-later (see [LICENSE](LICENSE))
- Goal: model device capabilities as Profile data + a generic GAIA frame/session core, shared by UI and CLI
- Status: core/CLI/tests/static audit automated; on-device protocol calibration still pending (see the [compatibility matrix](docs/compatibility.md))
- Repository: <https://github.com/wwek/opensoundctl> (issues, PRs and branches all live here)

```sh
git clone https://github.com/wwek/opensoundctl.git
```

<p align="center">
  <a href="README.md">English</a> | <a href="README.zh-CN.md">简体中文</a>
</p>

## Architecture

```mermaid
flowchart LR
    UI["Android Compose UI"] --> Session
    CLI["osctl command line"] --> Session
    Session["Session (state machine + capability facade)"] --> Client["GaiaClient (sync request/response, timeout/retry, events)"]
    Session --> Caps["Volume / EQ / UserEQ / Bass / 3D / Source / Subwoofer / Safety / Diagnostics"]
    Client --> Frame["gaia_frame (encode, checksum, segmentation)"]
    Client --> Transport["ITransport abstraction"]
    Frame --> Commands["gaia_commands (standard command table)"]
    Transport --> AndroidSPP["Android BluetoothSocket SPP"]
    Transport --> LinuxSPP["Linux/macOS RFCOMM"]
    Transport --> Mock["MockTransport (unit-test injection)"]
    Registry["ProfileRegistry + JSON Profile"] --> Session
```

| Path | Contents |
| --- | --- |
| `core/` | C++20 pure-std core: frames, client, capabilities, Profile, Session, registry |
| `profiles/` | Device data files (match rules, capability sets, command override tables) — no device names hardcoded |
| `android/` | Kotlin + Compose UI, SPP implementation, JNI bridge to the core Session |
| `cli/` | `osctl` command line, builds on Linux/macOS |
| `ios/` | iOS SwiftUI App (route 2: LAN TCP ↔ SPP bridge) + Objective-C++ core facade |
| `bridge/` | TCP ↔ SPP reference bridge (Python stdlib) and protocol notes |
| `tests/` | Lightweight assertion tests + golden frame replay, no external dependencies |
| `scripts/` | `ci.sh` full self-check, `audit.sh` repository audit |
| `docs/` | Protocol notes, compatibility matrix, self-check/review reports, icon & badges, emulator run log |

## Quick start

```sh
# 1. Linux build & tests (CMake >= 3.20, C++20)
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure

# 2. CLI smoke (on machines without Bluetooth it prints a clear hint and exits 2)
./build/osctl list; echo "exit=$?"

# 3. Android (needs ANDROID_HOME or android/local.properties)
cd android
./gradlew assembleDebug

# 4. Full self-check & audit
cd ../../scripts
./ci.sh
./audit.sh
```

## osctl CLI cheat sheet

Authoritative source: `platform/cli/main.cpp`. All device-bound subcommands share one path: load Profile → RFCOMM/SPP connect → run → close.

| Subcommand | Arguments | Purpose | Success output | Failure semantics |
| --- | --- | --- | --- | --- |
| `osctl list` | none | List local adapters and paired devices from the BlueZ cache | Adapter & device list, exit 0 | Adapter query fails (no Bluetooth/BlueZ) → exit **2**; extra args → exit 1 |
| `osctl connect <mac>` | Device MAC (e.g. `AA:BB:CC:DD:EE:FF`) | Connect, remember as “last device”, read status once | `connected to profile <id>` + status fields, exit 0 | Bad MAC → exit 1; connect failure (unpaired/off/out of range) or Profile mismatch → exit **2** |
| `osctl status` | none (uses last device) | Reconnect last device and read status | Volume/source/subwoofer/safety fields, exit 0 | No saved device → exit **2**; read failure → exit 1; unreadable fields noted on stderr, still exit 0 |
| `osctl volume get` | none | Read current volume | An integer within the Profile range, exit 0 | No saved device → exit **2**; device rejects/timeout → exit 1 |
| `osctl volume set <v>` | Integer within Profile `volume.min/max` (default 1–31) | Set volume | `volume set to <v>`, exit 0 | Out of range or non-integer → exit 1; no saved device → exit **2**; device rejects → exit 1 |
| `osctl eq get` | none | Read current EQ style | one of `flat`/`pop`/`rock`/`jazz`/`classical`/`bass`/`custom`, exit 0 | Same as `volume get` |
| `osctl eq set <style>` | One of the seven style names | Set EQ | `eq set to <style>`, exit 0 | Unknown style/device rejects → exit 1; no saved device → exit **2** |
| `osctl info` | none | Read diagnostics | `api_version`/`module_id`/`application_version`/`rssi`/`battery` where available, exit 0 | Same as `status`; unreadable fields noted on stderr, still exit 0 |
| `osctl` (no args) or unknown subcommand | — | Print usage to stderr | — | Exit 1 |

Exit codes:

- `0`: success.
- `1`: usage/argument errors, unknown commands, device-rejected commands, out-of-range volume — **command-level failures**.
- `2`: **environment-level failures** — no Bluetooth adapter, Profile load/match failure, no saved device, connection failure. CI asserts `osctl list` returns 2 on machines without Bluetooth.

Environment variables:

| Variable | Purpose | Default |
| --- | --- | --- |
| `OPENSOUNDCTL_DEVICE_NAME` | Device-name hint for Profile matching | `SoundBar` |
| `XDG_STATE_HOME` | Directory for the “last device” state file | `~/.local/state` |
| `OPENSOUNDCTL_PROFILE_DIR` | Profile directory (injected by CMake at build time; defaults to the in-tree `profiles/`) | in-tree `profiles/` |

## Android app

- Kotlin + Jetpack Compose, minSdk 26 (Android 8.0); talks to the same C++20 core as the CLI via JNI.
- UI v2 is a dark-first, commercial-grade audio control experience: device hero volume ring, full-width thick volume slider, seven-preset EQ pills with response preview, iOS-style sound enhancement cards, a dedicated device-details page for input source and readable diagnostics, radar scanning state, and Snackbar error feedback. Design DNA, tokens and page structure are documented in [docs/ui-design.md](docs/ui-design.md).
- Permissions: `BLUETOOTH_CONNECT` (runtime), `BLUETOOTH_SCAN` (`neverForLocation`); API ≤ 30 compat `BLUETOOTH`/`ACCESS_FINE_LOCATION`.
- **No `INTERNET` permission declared**: the app never goes online or uploads anything.
- Full emulator run log (KVM acceleration, cold-start time, screenshots, crash check): [docs/emulator-run.md](docs/emulator-run.md).

![OpenSoundCtl Android UI](docs/screenshots/home-connected.png)

## Best practices (usage & safety)

1. **Pair first, then control**. `osctl` does not pair: pair in system Bluetooth settings first, then `osctl connect <mac>`. On Android grant the `BLUETOOTH_CONNECT` runtime permission when prompted; if refused the app stops with a clear error instead of retrying.
2. **One device at a time**. The CLI state machine keeps one “last device”; a Session holds a single RFCOMM connection. Do not run multiple `osctl` processes against the same device, or alternate writes between the app and the CLI.
3. **Volume protection**. `volume set` rejects values outside the Profile `min/max` (default 1–31); still adjust in small steps, and never max out volume on connect, especially with headphones in the chain.
4. **No firmware upgrades**. This project contains no DFU and will not add it: do not send upgrade/boot private command frames, do not probe firmware interfaces with this transport.
5. **Read-only first**. On a new device use `get` commands (`status`/`volume get`/`eq get`/`info`) to confirm the link and encoding before `set` commands; the capability layer returns `Unsupported` for unknown commands instead of guessing payloads.
6. **Privacy: zero network**. The app has no `INTERNET` permission, the CLI only uses local Bluetooth; do not upload collected device data to third parties.
7. **Don’t claim “verified” before calibration**. Command override values in a Profile are community clues until calibrated on real hardware; never present them as official behavior.

## Contributing

### Adding a device Profile

1. Copy any JSON in `profiles/`, change its `id` and `display_name`.
2. Fill verifiable broadcast traits in `match.name_prefixes`, `service_uuids`, `vendor_id`; matching requires the SPP UUID plus at least one name/vendor clue.
3. Declare only command families the device truly supports in `capabilities`, and fill the `commands` override table (keys in `core/include/opensoundctl/capabilities.hpp`).
4. Add load/match assertions in `tests/test_profile.cpp`; for private payload formats add a golden frame test.
5. Run `scripts/ci.sh` and `scripts/audit.sh`; update the status in `docs/compatibility.md`, marking unverified devices “pending”.

Profile JSON schema example (placeholder values, structure only):

```json
{
  "id": "example_speaker_2015_spp",
  "display_name": "Example speaker (community-maintained SPP profile)",
  "notes": "Command values are community clues; calibrate on real hardware before claiming verified.",
  "match": {
    "name_prefixes": ["ExampleBar"],
    "service_uuids": ["00001101-0000-1000-8000-00805F9B34FB"],
    "vendor_id": null
  },
  "capabilities": {
    "volume": true,
    "eq": true
  },
  "volume": { "min": 1, "max": 31, "step": 1 },
  "commands": {
    "volume_get": 33281,
    "volume_set": 33282,
    "eq_get": 18,
    "eq_set": 17
  },
  "eq_styles": { "flat": 0, "pop": 1 },
  "sources": { "bluetooth": 0 }
}
```

### Issue guidelines

- Search for duplicates first; for new-device requests add clues (UUID, name prefix, observed behavior) to the matching row in `docs/compatibility.md`.
- Bug reports: repro steps, full `osctl` output (mask the tail of the MAC), `adb logcat` excerpt for Android, expected vs actual.

### PR / branch / commit guidelines

- One topic per PR; `./scripts/ci.sh` must pass locally before merging (including `audit.sh`).
- New source files need the `SPDX-License-Identifier: GPL-3.0-or-later` header; no leftover task markers in the repo.
- Branches: `feat/<topic>`, `fix/<topic>`, `docs/<topic>`; `main` is the stable line.
- Conventional commit prefixes: `feat:` / `fix:` / `docs:` / `chore:`; one subject line plus a motivation body.
- Keep docs changes (README, docs/, profiles/) in separate commits from code changes for easier review.

### Version & license

- Versioning: semver; currently v1.1.
- License: GPL-3.0-or-later; contributions are licensed under it by default.

## Known limitations

- Classic SPP is not available natively on iOS. The iOS SwiftUI app therefore uses route 2: it connects over LAN TCP to a small TCP ↔ SPP reference bridge (Classic SPP on the bridge side) and reuses the same C++20 core; see [docs/ios-bridge.md](docs/ios-bridge.md) and [bridge/README.md](bridge/README.md). On-device iOS calibration is still pending.
- No DFU/firmware upgrade, no cloud/networking features, no non-audio devices.
- GAIA frames follow the public constants and semantics; command override values in Profiles come from community clues and must be calibrated on hardware before claiming “verified”.
- All high-level commands are synchronous request/response; device-initiated events are dispatched via the `GaiaClient` event callback; the Android UI currently shows polled status only.

## Disclaimer

- This is an **unofficial** community project, unaffiliated with any hardware vendor; no vendor trademark is used or licensed.
- The implementation is based on public protocol constant names/semantics and community-compiled factual material; no closed-source code is copied.
- Profile match strings only identify device advertisements and imply no vendor endorsement; see [docs/compatibility.md](docs/compatibility.md) for the compatibility list.

## Supported devices

OpenSoundCtl grows its support matrix via device Profiles. Currently built in:

| Device | Transport | Status |
| --- | --- | --- |
| Xiaomi TV 2 / TV 3 soundbar (小米电视音响, 2014–2015) | Bluetooth Classic SPP | Pending on-device calibration |

Adding a device = drop one JSON into `profiles/` (match rules + command overrides) and register it in `docs/compatibility.md`; no core changes needed. Issues and PRs to extend device support are welcome.

- Bluetooth audio peripherals are third-party hardware: risks such as sudden volume changes or unexpected device state are the user’s own; do not test in settings where others are affected.