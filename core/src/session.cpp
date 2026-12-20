/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "opensoundctl/session.hpp"

#include <utility>

namespace opensoundctl {

const char* eq_style_name(const EqStyle style) noexcept {
    switch (style) {
        case EqStyle::Flat: return "flat";
        case EqStyle::Pop: return "pop";
        case EqStyle::Rock: return "rock";
        case EqStyle::Jazz: return "jazz";
        case EqStyle::Classical: return "classical";
        case EqStyle::BassBoost: return "bass";
        case EqStyle::Custom: return "custom";
    }
    return "custom";
}

std::optional<EqStyle> eq_style_from_name(const std::string& name) {
    if (name == "flat") return EqStyle::Flat;
    if (name == "pop") return EqStyle::Pop;
    if (name == "rock") return EqStyle::Rock;
    if (name == "jazz") return EqStyle::Jazz;
    if (name == "classical") return EqStyle::Classical;
    if (name == "bass" || name == "bass_boost") return EqStyle::BassBoost;
    if (name == "custom") return EqStyle::Custom;
    return std::nullopt;
}

const char* session_state_name(const SessionState state) noexcept {
    switch (state) {
        case SessionState::Disconnected: return "disconnected";
        case SessionState::Connecting: return "connecting";
        case SessionState::Ready: return "ready";
        case SessionState::Failed: return "failed";
    }
    return "unknown";
}

Session::Session(ITransport& transport, DeviceProfile profile)
    : transport_(transport),
      profile_(std::move(profile)),
      client_(transport_),
      volume_(client_, profile_),
      eq_(client_, profile_),
      user_eq_(client_, profile_),
      bass_boost_(client_, profile_, "bass boost", "bass_boost_get", "bass_boost_set",
                  profile_.capabilities.bass_boost),
      enhancement_3d_(client_, profile_, "3D enhancement", "enhancement_3d_get",
                      "enhancement_3d_set", profile_.capabilities.enhancement_3d),
      source_(client_, profile_),
      subwoofer_(client_, profile_, "subwoofer", "subwoofer_get", "subwoofer_set",
                 profile_.capabilities.subwoofer),
      safety_mode_(client_, profile_, "safety mode", "safety_get", "safety_set",
                   profile_.capabilities.safety_mode),
      diagnostics_(client_, profile_) {}

Result Session::connect() {
    if (state_ == SessionState::Ready) {
        return Result::success();
    }
    state_ = SessionState::Connecting;
    client_.reset_stream();
    const TransportStatus status = transport_.open();
    if (status != TransportStatus::Ok) {
        state_ = SessionState::Failed;
        return Result::failure(StatusCode::IoError, "could not open transport");
    }
    state_ = SessionState::Ready;
    return Result::success();
}

void Session::close() {
    transport_.close();
    client_.reset_stream();
    state_ = SessionState::Disconnected;
}

Result Session::status(DeviceStatus& out, std::string& notes) {
    out = DeviceStatus{};
    notes.clear();
    if (state_ != SessionState::Ready) {
        return Result::failure(StatusCode::NotConnected, std::string("session is ") +
                              session_state_name(state_));
    }
    bool any = false;
    std::string failures;
    const auto record = [&failures](const Result& result) {
        if (!result.ok()) {
            if (!failures.empty()) {
                failures += "; ";
            }
            failures += result.message;
        }
    };

    if (profile_.has_command("trace_get")) {
        Frame response;
        const Result trace = client_.request(*profile_.command("trace_get"), {}, response);
        if (trace.ok() && response.payload.size() >= 4) {
            out.a2dp_connected = response.payload[0] != 0;
            out.avrcp_connected = response.payload[1] != 0;
            out.subwoofer_connected = response.payload[2] != 0;
            for (const auto& entry : profile_.sources) {
                if (entry.second == response.payload[3]) {
                    out.source = entry.first;
                    break;
                }
            }
            if (!out.source) {
                out.source = "unknown";
            }
            any = true;
        } else {
            record(trace.ok() ? Result::failure(StatusCode::ProtocolError, "short TraceInfo payload") : trace);
        }
    }

    if (profile_.capabilities.volume) {
        std::uint8_t value = 0;
        const Result result = volume_.get(value);
        if (result.ok()) {
            out.volume = value;
            any = true;
        } else {
            record(result);
        }
    }
    if (profile_.capabilities.subwoofer && !out.subwoofer_connected) {
        bool connected = false;
        const Result result = subwoofer_.get(connected);
        if (result.ok()) {
            out.subwoofer_connected = connected;
            any = true;
        } else {
            record(result);
        }
    }
    if (profile_.capabilities.safety_mode) {
        bool enabled = false;
        const Result result = safety_mode_.get(enabled);
        if (result.ok()) {
            out.safety_mode = enabled;
            any = true;
        } else {
            record(result);
        }
    }
    if (profile_.capabilities.source && !out.source) {
        std::string source;
        const Result result = source_.get(source);
        if (result.ok()) {
            out.source = source;
            any = true;
        } else {
            record(result);
        }
    }
    notes = failures;
    if (!any) {
        return Result::failure(StatusCode::NotFound,
                               failures.empty() ? "no status fields available" : failures);
    }
    return Result::success();
}

Result Session::info(DiagnosticInfo& out, std::string& notes) {
    out = DiagnosticInfo{};
    notes.clear();
    if (state_ != SessionState::Ready) {
        return Result::failure(StatusCode::NotConnected, std::string("session is ") +
                              session_state_name(state_));
    }
    if (!profile_.capabilities.diagnostics) {
        return Result::failure(StatusCode::Unsupported, "diagnostics not supported by profile");
    }
    bool any = false;
    std::string failures;
    const auto record = [&failures](const Result& result) {
        if (!result.ok()) {
            if (!failures.empty()) {
                failures += "; ";
            }
            failures += result.message;
        }
    };
    std::uint16_t u16 = 0;
    Result field = diagnostics_.get_api_version(u16);
    if (field.ok()) {
        out.api_version = u16;
        any = true;
    } else {
        record(field);
    }
    field = diagnostics_.get_module_id(u16);
    if (field.ok()) {
        out.module_id = u16;
        any = true;
    } else {
        record(field);
    }
    std::string text;
    field = diagnostics_.get_application_version(text);
    if (field.ok()) {
        out.application_version = text;
        any = true;
    } else {
        record(field);
    }
    std::int8_t rssi = 0;
    field = diagnostics_.get_rssi(rssi);
    if (field.ok()) {
        out.rssi = rssi;
        any = true;
    } else {
        record(field);
    }
    std::uint8_t battery = 0;
    field = diagnostics_.get_battery(battery);
    if (field.ok()) {
        out.battery = battery;
        any = true;
    } else {
        record(field);
    }
    notes = failures;
    return any ? Result::success()
               : Result::failure(StatusCode::NotFound, "no diagnostics fields available");
}

std::vector<std::string> Session::supported_capabilities() const {
    std::vector<std::string> result;
    const auto add = [&result](bool supported, const char* name) {
        if (supported) {
            result.emplace_back(name);
        }
    };
    add(profile_.capabilities.volume, "volume");
    add(profile_.capabilities.eq, "eq");
    add(profile_.capabilities.user_eq, "user_eq");
    add(profile_.capabilities.bass_boost, "bass_boost");
    add(profile_.capabilities.enhancement_3d, "enhancement_3d");
    add(profile_.capabilities.source, "source");
    add(profile_.capabilities.subwoofer, "subwoofer");
    add(profile_.capabilities.safety_mode, "safety_mode");
    add(profile_.capabilities.diagnostics, "diagnostics");
    return result;
}

} // namespace opensoundctl
