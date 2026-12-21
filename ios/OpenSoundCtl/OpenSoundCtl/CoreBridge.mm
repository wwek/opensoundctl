/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#import "CoreBridge.h"

#include <chrono>
#include <memory>
#include <sstream>
#include <string>

#include "opensoundctl/registry.hpp"
#include "opensoundctl/session.hpp"

namespace {

using namespace opensoundctl;

NSString *DescribeError(const std::string &message) {
    if (message.empty()) {
        return @"Command failed";
    }
    NSString *text = [NSString stringWithUTF8String:message.c_str()];
    return text ?: @"Command failed";
}

/// Adapts the Swift Network.framework transport to ITransport.
class BridgeTransport final : public ITransport {
public:
    explicit BridgeTransport(id<OSCTransport> transport) : transport_(transport) {}

    TransportStatus open() override {
        opened_ = [transport_ oscOpen] == YES;
        return opened_ ? TransportStatus::Ok : TransportStatus::Error;
    }

    void close() override {
        opened_ = false;
        [transport_ oscClose];
    }

    [[nodiscard]] bool is_open() const override { return opened_; }

    TransportStatus write(const Bytes &data) override {
        if (!opened_) {
            return TransportStatus::Error;
        }
        if (data.empty()) {
            return TransportStatus::Ok;
        }
        NSData *payload = [NSData dataWithBytes:data.data() length:data.size()];
        return [transport_ oscWrite:payload] == YES ? TransportStatus::Ok : TransportStatus::Error;
    }

    TransportStatus read(Bytes &out, std::chrono::milliseconds timeout) override {
        out.clear();
        NSData *chunk = [transport_ oscReadTimeoutMs:static_cast<NSInteger>(timeout.count())];
        if (chunk == nil) {
            return [transport_ oscIsOpen] == YES ? TransportStatus::Timeout : TransportStatus::Closed;
        }
        if (chunk.length == 0) {
            return TransportStatus::Ok;
        }
        const auto *bytes = static_cast<const Byte *>(chunk.bytes);
        out.assign(bytes, bytes + chunk.length);
        return TransportStatus::Ok;
    }

    void set_notification(Notification callback) override { notification_ = std::move(callback); }

private:
    __unsafe_unretained id<OSCTransport> transport_;
    bool opened_{false};
    Notification notification_;
};

std::string ReadStatusText(const DeviceStatus &status) {
    std::ostringstream out;
    if (status.volume) out << "volume=" << static_cast<int>(*status.volume) << '\n';
    if (status.source) out << "source=" << *status.source << '\n';
    if (status.subwoofer_connected) {
        out << "subwoofer=" << (*status.subwoofer_connected ? "connected" : "disconnected") << '\n';
    }
    if (status.safety_mode) out << "safety=" << (*status.safety_mode ? "on" : "off") << '\n';
    if (status.a2dp_connected) {
        out << "a2dp=" << (*status.a2dp_connected ? "connected" : "disconnected") << '\n';
    }
    if (status.avrcp_connected) {
        out << "avrcp=" << (*status.avrcp_connected ? "connected" : "disconnected") << '\n';
    }
    return out.str();
}

std::string ReadInfoText(const DiagnosticInfo &info) {
    std::ostringstream out;
    if (info.api_version) out << "api_version=" << *info.api_version << '\n';
    if (info.module_id) out << "module_id=" << *info.module_id << '\n';
    if (info.application_version) {
        out << "application_version=" << *info.application_version << '\n';
    }
    if (info.rssi) out << "rssi=" << static_cast<int>(*info.rssi) << '\n';
    if (info.battery) out << "battery=" << static_cast<int>(*info.battery) << '\n';
    return out.str();
}

} // namespace

@interface CoreBridge ()
- (BOOL)requireReady;
@end

@implementation CoreBridge {
    id<OSCTransport> _transport;
    std::unique_ptr<BridgeTransport> _bridgeTransport;
    std::unique_ptr<Session> _session;
    NSString *_lastError;
}

- (instancetype)initWithTransport:(id<OSCTransport>)transport
                      profileJSON:(NSString *)profileJSON {
    self = [super init];
    if (self == nil) {
        return nil;
    }
    _lastError = nil;
    if (transport == nil || profileJSON == nil) {
        _lastError = @"Missing transport or profile";
        return self;
    }
    DeviceProfile profile;
    const std::string json = profileJSON.UTF8String ?: "";
    const Result parsed = parse_profile_json(json, profile);
    if (!parsed.ok()) {
        _lastError = DescribeError(parsed.message);
        return self;
    }
    _transport = transport;
    _bridgeTransport = std::make_unique<BridgeTransport>(transport);
    _session = std::make_unique<Session>(*_bridgeTransport, profile);
    return self;
}

- (nullable NSString *)lastError {
    return _lastError;
}

- (BOOL)connect {
    if (_session == nullptr) {
        if (_lastError == nil) {
            _lastError = @"Session is not initialized";
        }
        return NO;
    }
    const Result result = _session->connect();
    if (!result.ok()) {
        _lastError = DescribeError(result.message);
        return NO;
    }
    _lastError = nil;
    return YES;
}

- (void)closeSession {
    if (_session != nullptr) {
        _session->close();
    }
}

- (BOOL)requireReady {
    if (_session == nullptr) {
        _lastError = @"Session is not initialized";
        return NO;
    }
    if (_session->state() != SessionState::Ready) {
        _lastError = @"Bridge is not connected";
        return NO;
    }
    return YES;
}

- (nullable NSNumber *)volumeGet {
    if (![self requireReady]) return nil;
    std::uint8_t value = 0;
    const Result result = _session->volume().get(value);
    if (!result.ok()) {
        _lastError = DescribeError(result.message);
        return nil;
    }
    _lastError = nil;
    return @(value);
}

- (BOOL)volumeSet:(int)value {
    if (![self requireReady]) return NO;
    if (value < 0 || value > 255) {
        _lastError = @"Volume out of range";
        return NO;
    }
    const Result result = _session->volume().set(static_cast<std::uint8_t>(value));
    if (!result.ok()) {
        _lastError = DescribeError(result.message);
        return NO;
    }
    _lastError = nil;
    return YES;
}

- (nullable NSString *)eqGet {
    if (![self requireReady]) return nil;
    EqStyle style = EqStyle::Custom;
    const Result result = _session->eq().get(style);
    if (!result.ok()) {
        _lastError = DescribeError(result.message);
        return nil;
    }
    _lastError = nil;
    return [NSString stringWithUTF8String:eq_style_name(style)];
}

- (BOOL)eqSet:(NSString *)style {
    if (![self requireReady]) return NO;
    if (style == nil) {
        _lastError = @"Missing EQ style";
        return NO;
    }
    const Result result = _session->eq().set_named(style.UTF8String ?: "");
    if (!result.ok()) {
        _lastError = DescribeError(result.message);
        return NO;
    }
    _lastError = nil;
    return YES;
}

- (nullable NSNumber *)safetyGet {
    if (![self requireReady]) return nil;
    bool enabled = false;
    const Result result = _session->safety_mode().get(enabled);
    if (!result.ok()) {
        _lastError = DescribeError(result.message);
        return nil;
    }
    _lastError = nil;
    return @(enabled);
}

- (BOOL)safetySet:(BOOL)enabled {
    if (![self requireReady]) return NO;
    const Result result = _session->safety_mode().set(enabled == YES);
    if (!result.ok()) {
        _lastError = DescribeError(result.message);
        return NO;
    }
    _lastError = nil;
    return YES;
}

- (nullable NSNumber *)subwooferGet {
    if (![self requireReady]) return nil;
    bool connected = false;
    const Result result = _session->subwoofer().get(connected);
    if (!result.ok()) {
        _lastError = DescribeError(result.message);
        return nil;
    }
    _lastError = nil;
    return @(connected);
}

- (nullable NSString *)statusText {
    if (![self requireReady]) return nil;
    DeviceStatus status;
    std::string notes;
    const Result result = _session->status(status, notes);
    if (!result.ok()) {
        _lastError = DescribeError(result.message);
        return nil;
    }
    _lastError = nil;
    return [NSString stringWithUTF8String:ReadStatusText(status).c_str()];
}

- (nullable NSString *)infoText {
    if (![self requireReady]) return nil;
    DiagnosticInfo info;
    std::string notes;
    const Result result = _session->info(info, notes);
    if (!result.ok()) {
        _lastError = DescribeError(result.message);
        return nil;
    }
    _lastError = nil;
    return [NSString stringWithUTF8String:ReadInfoText(info).c_str()];
}

@end
