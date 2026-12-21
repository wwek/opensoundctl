/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Serial background queue owning one CoreBridge/Session instance. All C++
 * calls happen on this queue; completions are delivered on the main queue.
 */
import Foundation

enum ConnectFailure: Error {
    case invalidAddress
    case timeout
    case unreachable
    case closed
    case protocolError
    case profileLoad
    case sessionInit
}

struct CoreSnapshot {
    var statusText: String?
    var infoText: String?
    var volume: Int?
    var eq: String?
    var safety: Bool?
    var subwoofer: Bool?
}

final class CoreService {
    private let queue = DispatchQueue(label: "org.opensoundctl.core", qos: .userInitiated)
    private let profileJSON: String?
    private var core: CoreBridge?
    private var transport: BridgeTcpTransport?

    init(profileJSON: String?) {
        self.profileJSON = profileJSON
    }

    var hasProfile: Bool { profileJSON != nil }

    func connect(host: String, port: UInt16,
                 onDisconnect: @escaping (Int, String) -> Void,
                 completion: @escaping (ConnectFailure?) -> Void) {
        queue.async {
            self.closeLocked()
            guard let profile = self.profileJSON else {
                DispatchQueue.main.async { completion(.profileLoad) }
                return
            }
            let transport = BridgeTcpTransport(host: host, port: port)
            transport.onDisconnect = { code, reason in
                onDisconnect(code, reason)
            }
            let core = CoreBridge(transport: transport, profileJSON: profile)
            if !core.connect() {
                let errorCode = transport.oscErrorCode()
                let message = core.lastError ?? ""
                transport.onDisconnect = nil
                transport.oscClose()
                let failure: ConnectFailure
                if message.lowercased().contains("profile") {
                    failure = .profileLoad
                } else {
                    switch errorCode {
                    case BridgeErrorCode.invalidAddress.rawValue:
                        failure = .invalidAddress
                    case BridgeErrorCode.timeout.rawValue:
                        failure = .timeout
                    case BridgeErrorCode.protocolViolation.rawValue:
                        failure = .protocolError
                    case BridgeErrorCode.closed.rawValue:
                        failure = .closed
                    case BridgeErrorCode.unreachable.rawValue:
                        failure = .unreachable
                    default:
                        failure = message.isEmpty ? .unreachable : .sessionInit
                    }
                }
                DispatchQueue.main.async { completion(failure) }
                return
            }
            self.transport = transport
            self.core = core
            DispatchQueue.main.async { completion(nil) }
        }
    }

    func disconnect(completion: (() -> Void)? = nil) {
        queue.async {
            self.closeLocked()
            if let completion {
                DispatchQueue.main.async { completion() }
            }
        }
    }

    private func closeLocked() {
        core?.closeSession()
        transport?.onDisconnect = nil
        transport?.oscClose()
        core = nil
        transport = nil
    }

    func readSnapshot(completion: @escaping (CoreSnapshot) -> Void) {
        queue.async {
            guard let core = self.core else {
                DispatchQueue.main.async { completion(CoreSnapshot()) }
                return
            }
            var snapshot = CoreSnapshot()
            snapshot.statusText = core.statusText()
            snapshot.infoText = core.infoText()
            snapshot.volume = core.volumeGet()?.intValue
            snapshot.eq = core.eqGet()
            snapshot.safety = core.safetyGet()?.boolValue
            snapshot.subwoofer = core.subwooferGet()?.boolValue
            DispatchQueue.main.async { completion(snapshot) }
        }
    }

    func volumeSet(_ value: Int, completion: @escaping (Bool) -> Void) {
        queue.async {
            let ok = self.core?.volumeSet(Int32(value)) ?? false
            DispatchQueue.main.async { completion(ok) }
        }
    }

    func eqSet(_ style: String, completion: @escaping (Bool) -> Void) {
        queue.async {
            let ok = self.core?.eqSet(style) ?? false
            DispatchQueue.main.async { completion(ok) }
        }
    }

    func safetySet(_ enabled: Bool, completion: @escaping (Bool) -> Void) {
        queue.async {
            let ok = self.core?.safetySet(enabled) ?? false
            DispatchQueue.main.async { completion(ok) }
        }
    }

    func refreshStatusText(completion: @escaping (String?) -> Void) {
        queue.async {
            let text = self.core?.statusText()
            DispatchQueue.main.async { completion(text) }
        }
    }

    func refreshInfoText(completion: @escaping (String?) -> Void) {
        queue.async {
            let text = self.core?.infoText()
            DispatchQueue.main.async { completion(text) }
        }
    }
}
