/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Network.framework TCP client for the TCP <-> SPP bridge. Every payload is
 * carried in a big-endian uint32 length-prefixed frame; zero-length frames are
 * heartbeats and are consumed here before raw bytes reach the C++ core.
 */
import Foundation
import Network

enum BridgeErrorCode: Int {
    case none = 0
    case invalidAddress = 1
    case timeout = 2
    case unreachable = 3
    case closed = 4
    case protocolViolation = 5
}

final class BridgeTcpTransport: NSObject, OSCTransport {
    static let maxFrameBytes = 4096
    static let connectTimeout: TimeInterval = 5.0
    static let heartbeatInterval: TimeInterval = 10.0

    /// Called on the main queue when an established connection drops.
    var onDisconnect: ((Int, String) -> Void)?

    private let host: String
    private let port: UInt16
    private let queue = DispatchQueue(label: "org.opensoundctl.bridge.transport")
    private let condition = NSCondition()

    private var connection: NWConnection?
    private var heartbeatTimer: DispatchSourceTimer?
    private var rxBuffer = Data()
    private var chunks = Data()
    private var opened = false
    private var closed = false
    private var connectSemaphore: DispatchSemaphore?
    private var errorCodeValue = 0
    private var errorTextValue = ""

    init(host: String, port: UInt16) {
        self.host = host
        self.port = port
        super.init()
    }

    deinit {
        oscClose()
    }

    // MARK: - OSCTransport

    func oscOpen() -> Bool {
        condition.lock()
        rxBuffer.removeAll(keepingCapacity: true)
        chunks.removeAll(keepingCapacity: true)
        opened = false
        closed = false
        connectSemaphore = nil
        errorCodeValue = 0
        errorTextValue = ""
        condition.unlock()

        let trimmedHost = host.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !trimmedHost.isEmpty, !trimmedHost.contains(where: { $0.isWhitespace }),
              let nwPort = NWEndpoint.Port(rawValue: port), port > 0 else {
            setOpenFailure(.invalidAddress, "Invalid bridge address or port")
            return false
        }

        let connection = NWConnection(host: NWEndpoint.Host(trimmedHost), port: nwPort, using: .tcp)
        let semaphore = DispatchSemaphore(value: 0)
        condition.lock()
        self.connection = connection
        connectSemaphore = semaphore
        condition.unlock()

        connection.stateUpdateHandler = { [weak self] state in
            self?.handle(state: state, connection: connection)
        }
        connection.start(queue: queue)

        if semaphore.wait(timeout: .now() + Self.connectTimeout) == .timedOut {
            var timedOut = false
            condition.lock()
            if connectSemaphore != nil {
                connectSemaphore = nil
                errorCodeValue = BridgeErrorCode.timeout.rawValue
                errorTextValue = "Connection timed out"
                closed = true
                opened = false
                timedOut = true
            }
            condition.unlock()
            if timedOut {
                connection.cancel()
                condition.lock()
                if self.connection === connection {
                    self.connection = nil
                }
                condition.unlock()
            }
        }

        condition.lock()
        let ok = opened && !closed
        condition.unlock()
        return ok
    }

    func oscClose() {
        condition.lock()
        let timer = heartbeatTimer
        heartbeatTimer = nil
        let active = connection
        connection = nil
        let semaphore = connectSemaphore
        connectSemaphore = nil
        opened = false
        closed = true
        rxBuffer.removeAll()
        chunks.removeAll()
        condition.broadcast()
        condition.unlock()

        timer?.cancel()
        active?.cancel()
        semaphore?.signal()
    }

    func oscIsOpen() -> Bool {
        condition.lock()
        defer { condition.unlock() }
        return opened && !closed
    }

    func oscWrite(_ data: Data) -> Bool {
        guard oscIsOpen() else { return false }
        // All NWConnection sends happen on `queue` so frames never interleave
        // with heartbeats or with each other.
        queue.async { [weak self] in
            self?.sendFrame(data)
        }
        return true
    }

    func oscReadTimeoutMs(_ timeoutMs: Int) -> Data? {
        condition.lock()
        let deadline = Date().addingTimeInterval(Double(max(0, timeoutMs)) / 1000.0)
        while chunks.isEmpty && opened && !closed {
            if !condition.wait(until: deadline) {
                break
            }
        }
        if !chunks.isEmpty {
            let out = chunks
            chunks.removeAll(keepingCapacity: true)
            condition.unlock()
            return out
        }
        condition.unlock()
        return nil
    }

    func oscErrorCode() -> Int {
        condition.lock()
        defer { condition.unlock() }
        return errorCodeValue
    }

    func oscErrorDescription() -> String {
        condition.lock()
        defer { condition.unlock() }
        return errorTextValue
    }

    // MARK: - Connection internals

    private func handle(state: NWConnection.State, connection: NWConnection) {
        switch state {
        case .ready:
            condition.lock()
            let cancelled = closed
            let semaphore = cancelled ? nil : connectSemaphore
            if !cancelled {
                opened = true
                connectSemaphore = nil
            }
            condition.unlock()
            guard !cancelled else {
                connection.cancel()
                return
            }
            semaphore?.signal()
            startHeartbeat(for: connection)
            receiveNext(on: connection)
        case .failed(let error):
            finishFailure(code: Self.map(error), text: error.localizedDescription, for: connection)
        case .waiting(let error):
            // Keep waiting until ready or timeout: on first use iOS may show the
            // Local Network prompt while the connection sits in `.waiting`.
            condition.lock()
            if errorCodeValue == 0 {
                errorCodeValue = Self.map(error)
                errorTextValue = error.localizedDescription
            }
            condition.unlock()
        case .cancelled:
            condition.lock()
            let semaphore = connectSemaphore
            connectSemaphore = nil
            condition.unlock()
            semaphore?.signal()
        case .setup, .preparing:
            break
        @unknown default:
            break
        }
    }

    private func startHeartbeat(for connection: NWConnection) {
        let timer = DispatchSource.makeTimerSource(queue: queue)
        timer.schedule(deadline: .now() + Self.heartbeatInterval, repeating: Self.heartbeatInterval)
        timer.setEventHandler { [weak self] in
            self?.sendFrame(Data())
        }
        condition.lock()
        if closed || !opened || heartbeatTimer != nil {
            condition.unlock()
            timer.cancel()
            return
        }
        heartbeatTimer = timer
        condition.unlock()
        timer.resume()
    }

    private func sendFrame(_ payload: Data) {
        condition.lock()
        let active = opened && !closed
        let connection = self.connection
        condition.unlock()
        guard active, let connection else { return }
        if payload.count > Self.maxFrameBytes {
            finishFailure(code: BridgeErrorCode.protocolViolation.rawValue,
                          text: "Bridge payload too large", for: connection)
            return
        }
        var frame = Data(capacity: 4 + payload.count)
        let length = UInt32(payload.count)
        frame.append(UInt8((length >> 24) & 0xFF))
        frame.append(UInt8((length >> 16) & 0xFF))
        frame.append(UInt8((length >> 8) & 0xFF))
        frame.append(UInt8(length & 0xFF))
        frame.append(payload)
        connection.send(content: frame, contentContext: .defaultMessage, isComplete: true,
                        completion: .contentProcessed { [weak self] error in
            if let error {
                self?.finishFailure(code: BridgeErrorCode.closed.rawValue,
                                    text: error.localizedDescription, for: connection)
            }
        })
    }

    private func receiveNext(on connection: NWConnection) {
        connection.receive(minimumIncompleteLength: 1, maximumLength: 4096) { [weak self] data, _, isComplete, error in
            guard let self else { return }
            if let data, !data.isEmpty {
                self.ingest(data, from: connection)
            }
            if let error {
                self.finishFailure(code: BridgeErrorCode.closed.rawValue,
                                   text: error.localizedDescription, for: connection)
                return
            }
            if isComplete {
                self.finishFailure(code: BridgeErrorCode.closed.rawValue,
                                   text: "Bridge closed the connection", for: connection)
                return
            }
            if self.oscIsOpen() {
                self.receiveNext(on: connection)
            }
        }
    }

    private func ingest(_ data: Data, from connection: NWConnection) {
        var violation: String?
        condition.lock()
        if closed {
            condition.unlock()
            return
        }
        rxBuffer.append(data)
        while rxBuffer.count >= 4 {
            let base = rxBuffer.startIndex
            let b0 = UInt32(rxBuffer[base])
            let b1 = UInt32(rxBuffer[base + 1])
            let b2 = UInt32(rxBuffer[base + 2])
            let b3 = UInt32(rxBuffer[base + 3])
            let length = Int((b0 << 24) | (b1 << 16) | (b2 << 8) | b3)
            if length > Self.maxFrameBytes {
                violation = "Bridge frame exceeds \(Self.maxFrameBytes) bytes"
                rxBuffer.removeAll()
                break
            }
            let total = 4 + length
            if rxBuffer.count < total {
                break
            }
            if length > 0 {
                let payloadStart = base + 4
                chunks.append(rxBuffer.subdata(in: payloadStart..<(payloadStart + length)))
            }
            rxBuffer.removeSubrange(base..<(base + total))
        }
        if !chunks.isEmpty {
            condition.broadcast()
        }
        condition.unlock()
        if let violation {
            finishFailure(code: BridgeErrorCode.protocolViolation.rawValue,
                          text: violation, for: connection)
        }
    }

    private func finishFailure(code: Int, text: String, for connection: NWConnection) {
        condition.lock()
        let wasOpen = opened
        let semaphore = connectSemaphore
        connectSemaphore = nil
        opened = false
        closed = true
        if errorCodeValue == 0 {
            errorCodeValue = code
            errorTextValue = text
        }
        let finalCode = errorCodeValue
        let finalText = errorTextValue
        let timer = heartbeatTimer
        heartbeatTimer = nil
        let callback = wasOpen ? onDisconnect : nil
        condition.broadcast()
        condition.unlock()

        timer?.cancel()
        connection.cancel()
        condition.lock()
        if self.connection === connection {
            self.connection = nil
        }
        condition.unlock()
        semaphore?.signal()
        if let callback {
            DispatchQueue.main.async {
                callback(finalCode, finalText)
            }
        }
    }

    private func setOpenFailure(_ code: BridgeErrorCode, _ text: String) {
        condition.lock()
        errorCodeValue = code.rawValue
        errorTextValue = text
        opened = false
        closed = true
        condition.unlock()
    }

    private static func map(_ error: NWError) -> Int {
        if case .posix(let code) = error {
            switch code {
            case .ETIMEDOUT:
                return BridgeErrorCode.timeout.rawValue
            case .ECONNREFUSED, .ENETUNREACH, .EHOSTUNREACH, .EACCES, .EPERM:
                return BridgeErrorCode.unreachable.rawValue
            default:
                return BridgeErrorCode.unreachable.rawValue
            }
        }
        return BridgeErrorCode.unreachable.rawValue
    }
}
