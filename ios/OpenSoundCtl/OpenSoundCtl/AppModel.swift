/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * UI state holder. Protocol work is delegated to the C++20 core through
 * CoreService; the bridge TCP transport supplies the byte stream.
 */
import Combine
import Foundation

struct DeviceStatusInfo {
    var volume: Int?
    var source: String?
    var subwooferConnected: Bool?
    var safetyEnabled: Bool?
    var a2dpConnected: Bool?
    var avrcpConnected: Bool?
}

struct DiagnosticsInfo {
    var firmwareVersion: String?
    var moduleId: String?
    var apiVersion: String?
    var rssi: Int?
    var battery: Int?
}

struct SnackbarMessage: Identifiable, Equatable {
    let id = UUID()
    let key: String
}

final class AppModel: ObservableObject {
    @Published var host: String = "192.168.1.50"
    @Published var port: String = "8765"
    @Published var isConnecting = false
    @Published var isConnected = false
    @Published var isDemoMode = false
    @Published var deviceName = "SoundBar"
    @Published var profileDisplayName = "SoundBar"
    @Published var volume = 1
    let volumeMax = 31
    @Published var eqStyle = "flat"
    @Published var pendingEq: String?
    @Published var safetyMode = false
    @Published var subwooferLinked = false
    @Published var source: String?
    @Published var statusInfo = DeviceStatusInfo()
    @Published var diagnosticInfo = DiagnosticsInfo()
    @Published var savingVolume = false
    @Published var savingSafety = false
    @Published var refreshingDiagnostics = false
    @Published var snackbar: SnackbarMessage?

    private let service: CoreService
    private var snackbarWorkItem: DispatchWorkItem?

    init() {
        let profileJSON = AppModel.loadProfileJSON()
        service = CoreService(profileJSON: profileJSON)
        if let profileJSON {
            profileDisplayName = AppModel.parseProfileDisplayName(profileJSON)
            deviceName = profileDisplayName
        }
    }

    // MARK: - Connection

    func connect() {
        guard !isConnecting else { return }
        let trimmedHost = host.trimmingCharacters(in: .whitespacesAndNewlines)
        let trimmedPort = port.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !trimmedHost.isEmpty,
              !trimmedHost.contains(where: { $0.isWhitespace }),
              let portValue = UInt16(trimmedPort), portValue > 0 else {
            showSnackbar("error_invalid_address")
            return
        }
        guard service.hasProfile else {
            showSnackbar("error_profile_load")
            return
        }
        disconnectState()
        isConnecting = true
        isDemoMode = false
        service.connect(host: trimmedHost, port: portValue, onDisconnect: { [weak self] _, _ in
            DispatchQueue.main.async {
                self?.bridgeDidDisconnect()
            }
        }, completion: { [weak self] failure in
            guard let self else { return }
            self.isConnecting = false
            if let failure {
                self.isConnected = false
                self.showSnackbar(AppModel.snackbarKey(for: failure))
                return
            }
            self.isConnected = true
            self.deviceName = self.profileDisplayName
            self.clearProtocolState()
            self.readInitialState()
        })
    }

    func disconnect() {
        service.disconnect()
        disconnectState()
        isDemoMode = false
    }

    private func disconnectState() {
        isConnected = false
        isConnecting = false
        pendingEq = nil
        savingSafety = false
        savingVolume = false
        refreshingDiagnostics = false
        clearProtocolState()
    }

    private func clearProtocolState() {
        statusInfo = DeviceStatusInfo()
        diagnosticInfo = DiagnosticsInfo()
        source = nil
        subwooferLinked = false
        safetyMode = false
    }

    private func bridgeDidDisconnect() {
        guard isConnected, !isDemoMode else { return }
        disconnectState()
        showSnackbar("error_bridge_closed")
    }

    private func readInitialState() {
        service.readSnapshot { [weak self] snapshot in
            guard let self, self.isConnected else { return }
            if let status = snapshot.statusText {
                self.applyStatus(status)
            }
            if let info = snapshot.infoText {
                self.applyInfo(info)
            }
            if let value = snapshot.volume, value >= 1 {
                self.volume = value.clamped(to: 1...self.volumeMax)
            }
            if let style = snapshot.eq {
                self.eqStyle = style
            }
            if let safety = snapshot.safety {
                self.safetyMode = safety
            }
            if let subwoofer = snapshot.subwoofer {
                self.subwooferLinked = subwoofer
            }
        }
    }

    // MARK: - Commands

    func setVolume(_ value: Int) {
        guard isConnected else {
            showSnackbar("error_not_connected")
            return
        }
        let target = value.clamped(to: 1...volumeMax)
        volume = target
        if isDemoMode {
            savingVolume = true
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.3) { [weak self] in
                guard let self else { return }
                self.statusInfo.volume = target
                self.savingVolume = false
            }
            return
        }
        savingVolume = true
        service.volumeSet(target) { [weak self] ok in
            guard let self else { return }
            self.savingVolume = false
            if ok {
                self.statusInfo.volume = target
            } else {
                self.showSnackbar("error_command_failed")
            }
        }
    }

    func setEq(_ style: String) {
        guard isConnected else {
            showSnackbar("error_not_connected")
            return
        }
        guard pendingEq == nil else { return }
        pendingEq = style
        if isDemoMode {
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.35) { [weak self] in
                guard let self else { return }
                self.eqStyle = style
                self.pendingEq = nil
            }
            return
        }
        service.eqSet(style) { [weak self] ok in
            guard let self else { return }
            self.pendingEq = nil
            if ok {
                self.eqStyle = style
            } else {
                self.showSnackbar("error_command_failed")
            }
        }
    }

    func setSafety(_ enabled: Bool) {
        guard isConnected else {
            showSnackbar("error_not_connected")
            return
        }
        guard !savingSafety else { return }
        savingSafety = true
        if isDemoMode {
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.4) { [weak self] in
                guard let self else { return }
                self.safetyMode = enabled
                self.statusInfo.safetyEnabled = enabled
                self.savingSafety = false
            }
            return
        }
        service.safetySet(enabled) { [weak self] ok in
            guard let self else { return }
            self.savingSafety = false
            if ok {
                self.safetyMode = enabled
                self.statusInfo.safetyEnabled = enabled
            } else {
                self.showSnackbar("error_command_failed")
            }
        }
    }

    func refreshDiagnostics() {
        guard isConnected, !refreshingDiagnostics else { return }
        refreshingDiagnostics = true
        if isDemoMode {
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.45) { [weak self] in
                self?.refreshingDiagnostics = false
            }
            return
        }
        service.refreshInfoText { [weak self] text in
            guard let self else { return }
            self.refreshingDiagnostics = false
            guard self.isConnected else { return }
            if let text {
                self.applyInfo(text)
            } else {
                self.showSnackbar("error_diagnostics_failed")
            }
        }
    }

    // MARK: - Launch arguments (DEBUG builds only)

    /// Screenshot / smoke-test helper: `-OSCHost`, `-OSCPort`, `--demo`,
    /// `--demo-eq-bass`. Ignored in release builds.
    func applyLaunchArguments() {
        #if DEBUG
        let args = ProcessInfo.processInfo.arguments
        if let index = args.firstIndex(of: "-OSCHost"), index + 1 < args.count {
            host = args[index + 1]
        }
        if let index = args.firstIndex(of: "-OSCPort"), index + 1 < args.count {
            port = args[index + 1]
        }
        if args.contains("--demo") {
            enterDemoMode()
            if args.contains("--demo-eq-bass") {
                eqStyle = "bass"
            }
        }
        #endif
    }

    static var launchOpensDetail: Bool {
        #if DEBUG
        return ProcessInfo.processInfo.arguments.contains("--screen-detail")
        #else
        return false
        #endif
    }

    static var launchAutoConnects: Bool {
        #if DEBUG
        return ProcessInfo.processInfo.arguments.contains("--auto-connect")
        #else
        return false
        #endif
    }

    // MARK: - Demo (DEBUG builds only)

    func enterDemoMode() {
        #if DEBUG
        service.disconnect()
        disconnectState()
        isDemoMode = true
        isConnected = true
        deviceName = NSLocalizedString("demo_device_name", comment: "")
        profileDisplayName = NSLocalizedString("demo_profile_name", comment: "")
        volume = 22
        eqStyle = "rock"
        safetyMode = false
        subwooferLinked = true
        source = "bluetooth"
        statusInfo = DeviceStatusInfo(
            volume: 22,
            source: "bluetooth",
            subwooferConnected: true,
            safetyEnabled: false,
            a2dpConnected: true,
            avrcpConnected: true
        )
        diagnosticInfo = DiagnosticsInfo(
            firmwareVersion: "1.2.4",
            moduleId: "1025",
            apiVersion: "1.0",
            rssi: -58,
            battery: 86
        )
        #endif
    }

    // MARK: - Snackbar

    func showSnackbar(_ key: String) {
        let message = SnackbarMessage(key: key)
        snackbar = message
        snackbarWorkItem?.cancel()
        let work = DispatchWorkItem { [weak self] in
            if self?.snackbar?.id == message.id {
                self?.snackbar = nil
            }
        }
        snackbarWorkItem = work
        DispatchQueue.main.asyncAfter(deadline: .now() + 5.0, execute: work)
    }

    func dismissSnackbar() {
        snackbarWorkItem?.cancel()
        snackbar = nil
    }

    // MARK: - Parsing helpers

    private func applyStatus(_ text: String) {
        let values = AppModel.parseKeyValues(text)
        let parsedVolume = values["volume"].flatMap { Int($0) }
        let parsedSource = values["source"]
        let parsedSubwoofer = values["subwoofer"].map { $0 == "connected" }
        let parsedSafety = values["safety"].map { $0 == "on" }
        let parsedA2dp = values["a2dp"].map { $0 == "connected" }
        let parsedAvrcp = values["avrcp"].map { $0 == "connected" }
        statusInfo = DeviceStatusInfo(
            volume: parsedVolume,
            source: parsedSource,
            subwooferConnected: parsedSubwoofer,
            safetyEnabled: parsedSafety,
            a2dpConnected: parsedA2dp,
            avrcpConnected: parsedAvrcp
        )
        if let parsedVolume {
            volume = parsedVolume.clamped(to: 1...volumeMax)
        }
        if let parsedSource {
            source = parsedSource
        }
        if let parsedSubwoofer {
            subwooferLinked = parsedSubwoofer
        }
        if let parsedSafety {
            safetyMode = parsedSafety
        }
    }

    private func applyInfo(_ text: String) {
        let values = AppModel.parseKeyValues(text)
        diagnosticInfo = DiagnosticsInfo(
            firmwareVersion: values["application_version"].flatMap { $0.isEmpty ? nil : $0 },
            moduleId: values["module_id"].flatMap { $0.isEmpty ? nil : $0 },
            apiVersion: values["api_version"].flatMap { $0.isEmpty ? nil : $0 },
            rssi: values["rssi"].flatMap { Int($0) },
            battery: values["battery"].flatMap { Int($0) }
        )
    }

    private static func parseKeyValues(_ text: String) -> [String: String] {
        var values: [String: String] = [:]
        for line in text.split(whereSeparator: { $0 == "\n" || $0 == "\r" }) {
            guard let separator = line.firstIndex(of: "=") else { continue }
            let key = line[..<separator].trimmingCharacters(in: .whitespaces)
            let value = line[line.index(after: separator)...].trimmingCharacters(in: .whitespaces)
            if !key.isEmpty {
                values[key] = value
            }
        }
        return values
    }

    private static func loadProfileJSON() -> String? {
        let urls = Bundle.main.urls(forResourcesWithExtension: "json", subdirectory: "profiles")
            ?? Bundle.main.urls(forResourcesWithExtension: "json", subdirectory: nil)
        guard let url = urls?.first(where: { $0.lastPathComponent.contains("soundbar") }) ?? urls?.first,
              let data = try? Data(contentsOf: url),
              let text = String(data: data, encoding: .utf8) else {
            return nil
        }
        return text
    }

    private static func parseProfileDisplayName(_ json: String) -> String {
        guard let regex = try? NSRegularExpression(pattern: "\"display_name\"\\s*:\\s*\"([^\"]+)\""),
              let match = regex.firstMatch(in: json, range: NSRange(json.startIndex..., in: json)),
              let range = Range(match.range(at: 1), in: json) else {
            return NSLocalizedString("profile_fallback_name", comment: "")
        }
        let raw = String(json[range])
        let short = raw.split(separator: "(", maxSplits: 1, omittingEmptySubsequences: true).first
            .map { $0.trimmingCharacters(in: .whitespaces) } ?? raw
        return short.isEmpty ? NSLocalizedString("profile_fallback_name", comment: "") : short
    }

    private static func snackbarKey(for failure: ConnectFailure) -> String {
        switch failure {
        case .invalidAddress: return "error_invalid_address"
        case .timeout: return "error_connect_timeout"
        case .unreachable: return "error_connect_unreachable"
        case .closed: return "error_bridge_closed"
        case .protocolError: return "error_bridge_protocol"
        case .profileLoad: return "error_profile_load"
        case .sessionInit: return "error_session_init"
        }
    }
}

private extension Int {
    func clamped(to range: ClosedRange<Int>) -> Int {
        Swift.min(Swift.max(self, range.lowerBound), range.upperBound)
    }
}
