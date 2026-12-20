/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Capability families. Each family maps high-level intent onto GAIA commands
 * configured by the active DeviceProfile; no device identity is hardcoded here.
 */
#ifndef OPENSOUNDCTL_CAPABILITIES_HPP
#define OPENSOUNDCTL_CAPABILITIES_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "opensoundctl/gaia_client.hpp"
#include "opensoundctl/profile.hpp"
#include "opensoundctl/result.hpp"

namespace opensoundctl {

enum class EqStyle { Flat, Pop, Rock, Jazz, Classical, BassBoost, Custom };

[[nodiscard]] const char* eq_style_name(EqStyle style) noexcept;
[[nodiscard]] std::optional<EqStyle> eq_style_from_name(const std::string& name);

struct UserEq {
    static constexpr std::size_t band_count = 10;
    std::array<std::int8_t, static_cast<std::size_t>(band_count)> bands{};
};

struct DeviceStatus {
    std::optional<std::uint8_t> volume;
    std::optional<bool> subwoofer_connected;
    std::optional<bool> safety_mode;
    std::optional<std::string> source;
    std::optional<bool> a2dp_connected;
    std::optional<bool> avrcp_connected;
};

struct DiagnosticInfo {
    std::optional<std::uint16_t> api_version;
    std::optional<std::uint16_t> module_id;
    std::optional<std::string> application_version;
    std::optional<std::int8_t> rssi;
    std::optional<std::uint8_t> battery;
};

namespace detail {

inline Result unsupported(const char* capability) {
    return Result::failure(StatusCode::Unsupported, std::string(capability) + " not supported by profile");
}

inline Result command_missing(const char* capability, const char* command) {
    return Result::failure(StatusCode::Unsupported,
                           std::string(capability) + " requires missing command '" + command + "'");
}

inline std::uint16_t read_be16(const Bytes& payload) {
    if (payload.size() < 2) {
        return 0;
    }
    return static_cast<std::uint16_t>((static_cast<std::uint16_t>(payload[0]) << 8) |
                                      static_cast<std::uint16_t>(payload[1]));
}

inline std::string read_text(const Bytes& payload) {
    std::string text;
    text.reserve(payload.size());
    for (const Byte byte : payload) {
        if (byte != 0) {
            text.push_back(static_cast<char>(byte));
        }
    }
    return text;
}

} // namespace detail

class VolumeControl {
public:
    VolumeControl(GaiaClient& client, const DeviceProfile& profile)
        : client_(client), profile_(profile) {}

    [[nodiscard]] Result get(std::uint8_t& value) {
        if (!profile_.capabilities.volume) {
            return detail::unsupported("volume");
        }
        const auto command = profile_.command("volume_get");
        if (!command) {
            return detail::command_missing("volume", "volume_get");
        }
        Frame response;
        Result result = client_.request(*command, {}, response);
        if (!result.ok()) {
            return result;
        }
        if (response.payload.empty()) {
            return Result::failure(StatusCode::ProtocolError, "volume response has no payload");
        }
        value = response.payload.front();
        if (value < profile_.volume.min || value > profile_.volume.max) {
            return Result::failure(StatusCode::ProtocolError, "volume response out of profile range");
        }
        return Result::success();
    }

    [[nodiscard]] Result set(std::uint8_t value) {
        if (!profile_.capabilities.volume) {
            return detail::unsupported("volume");
        }
        const auto command = profile_.command("volume_set");
        if (!command) {
            return detail::command_missing("volume", "volume_set");
        }
        if (value < profile_.volume.min || value > profile_.volume.max) {
            return Result::failure(StatusCode::InvalidArgument, "volume out of profile range");
        }
        Frame response;
        return client_.request(*command, Bytes{value}, response);
    }

    [[nodiscard]] Result step(int delta) {
        if (!profile_.capabilities.volume) {
            return detail::unsupported("volume");
        }
        const auto command = profile_.command("volume_change");
        if (!command) {
            return detail::command_missing("volume", "volume_change");
        }
        if (delta > 127 || delta < -128) {
            return Result::failure(StatusCode::InvalidArgument, "volume delta out of range");
        }
        Frame response;
        return client_.request(*command, Bytes{static_cast<Byte>(static_cast<std::int8_t>(delta))}, response);
    }

    [[nodiscard]] const VolumeSpec& spec() const noexcept { return profile_.volume; }

private:
    GaiaClient& client_;
    const DeviceProfile& profile_;
};

class EqControl {
public:
    EqControl(GaiaClient& client, const DeviceProfile& profile)
        : client_(client), profile_(profile) {}

    [[nodiscard]] Result get(EqStyle& style) {
        if (!profile_.capabilities.eq) {
            return detail::unsupported("EQ");
        }
        const auto command = profile_.command("eq_get");
        if (!command) {
            return detail::command_missing("EQ", "eq_get");
        }
        Frame response;
        Result result = client_.request(*command, {}, response);
        if (!result.ok()) {
            return result;
        }
        if (response.payload.empty()) {
            return Result::failure(StatusCode::ProtocolError, "EQ response has no payload");
        }
        for (const auto& entry : profile_.eq_styles) {
            if (entry.second == response.payload.front()) {
                const auto parsed = eq_style_from_name(entry.first);
                if (parsed) {
                    style = *parsed;
                    return Result::success();
                }
            }
        }
        style = EqStyle::Custom;
        return Result::success();
    }

    [[nodiscard]] Result set(EqStyle style) { return set_named(eq_style_name(style)); }

    [[nodiscard]] Result set_named(const std::string& name) {
        if (!profile_.capabilities.eq) {
            return detail::unsupported("EQ");
        }
        const auto command = profile_.command("eq_set");
        if (!command) {
            return detail::command_missing("EQ", "eq_set");
        }
        const auto it = profile_.eq_styles.find(name);
        if (it == profile_.eq_styles.end()) {
            return Result::failure(StatusCode::InvalidArgument, "unknown EQ style: " + name);
        }
        Frame response;
        return client_.request(*command, Bytes{it->second}, response);
    }

private:
    GaiaClient& client_;
    const DeviceProfile& profile_;
};

class UserEqControl {
public:
    UserEqControl(GaiaClient& client, const DeviceProfile& profile)
        : client_(client), profile_(profile) {}

    [[nodiscard]] Result get(UserEq& eq) {
        if (!profile_.capabilities.user_eq) {
            return detail::unsupported("user EQ");
        }
        const auto command = profile_.command("user_eq_get");
        if (!command) {
            return detail::command_missing("user EQ", "user_eq_get");
        }
        Frame response;
        Result result = client_.request(*command, {}, response);
        if (!result.ok()) {
            return result;
        }
        if (response.payload.size() < UserEq::band_count) {
            return Result::failure(StatusCode::ProtocolError, "user EQ response too short");
        }
        for (std::size_t i = 0; i < UserEq::band_count; ++i) {
            eq.bands[i] = static_cast<std::int8_t>(response.payload[i]);
        }
        return Result::success();
    }

    [[nodiscard]] Result set(const UserEq& eq) {
        if (!profile_.capabilities.user_eq) {
            return detail::unsupported("user EQ");
        }
        const auto command = profile_.command("user_eq_set");
        if (!command) {
            return detail::command_missing("user EQ", "user_eq_set");
        }
        Bytes payload;
        payload.reserve(UserEq::band_count);
        for (const std::int8_t band : eq.bands) {
            payload.push_back(static_cast<Byte>(band));
        }
        Frame response;
        return client_.request(*command, payload, response);
    }

private:
    GaiaClient& client_;
    const DeviceProfile& profile_;
};

class BooleanSwitch {
public:
    BooleanSwitch(GaiaClient& client, const DeviceProfile& profile, std::string capability,
                  std::string get_command, std::string set_command, bool supported)
        : client_(client), profile_(profile), capability_(std::move(capability)),
          get_command_(std::move(get_command)), set_command_(std::move(set_command)),
          supported_(supported) {}

    [[nodiscard]] Result get(bool& value) {
        if (!supported_) {
            return detail::unsupported(capability_.c_str());
        }
        const auto command = profile_.command(get_command_);
        if (!command) {
            return detail::command_missing(capability_.c_str(), get_command_.c_str());
        }
        Frame response;
        Result result = client_.request(*command, {}, response);
        if (!result.ok()) {
            return result;
        }
        if (response.payload.empty()) {
            return Result::failure(StatusCode::ProtocolError, capability_ + " response has no payload");
        }
        value = response.payload.front() != 0;
        return Result::success();
    }

    [[nodiscard]] Result set(bool value) {
        if (!supported_) {
            return detail::unsupported(capability_.c_str());
        }
        const auto command = profile_.command(set_command_);
        if (!command) {
            return detail::command_missing(capability_.c_str(), set_command_.c_str());
        }
        Frame response;
        return client_.request(*command, Bytes{static_cast<Byte>(value ? 1 : 0)}, response);
    }

private:
    GaiaClient& client_;
    const DeviceProfile& profile_;
    std::string capability_;
    std::string get_command_;
    std::string set_command_;
    bool supported_;
};

class SourceControl {
public:
    SourceControl(GaiaClient& client, const DeviceProfile& profile)
        : client_(client), profile_(profile) {}

    [[nodiscard]] Result get(std::string& source) {
        if (!profile_.capabilities.source) {
            return detail::unsupported("source");
        }
        const auto command = profile_.command("source_get");
        if (!command) {
            return detail::command_missing("source", "source_get");
        }
        Frame response;
        Result result = client_.request(*command, {}, response);
        if (!result.ok()) {
            return result;
        }
        if (response.payload.empty()) {
            return Result::failure(StatusCode::ProtocolError, "source response has no payload");
        }
        for (const auto& entry : profile_.sources) {
            if (entry.second == response.payload.front()) {
                source = entry.first;
                return Result::success();
            }
        }
        source = "unknown";
        return Result::success();
    }

    [[nodiscard]] Result set(const std::string& source) {
        if (!profile_.capabilities.source) {
            return detail::unsupported("source");
        }
        const auto command = profile_.command("source_set");
        if (!command) {
            return detail::command_missing("source", "source_set");
        }
        const auto it = profile_.sources.find(source);
        if (it == profile_.sources.end()) {
            return Result::failure(StatusCode::InvalidArgument, "unknown source: " + source);
        }
        Frame response;
        return client_.request(*command, Bytes{it->second}, response);
    }

private:
    GaiaClient& client_;
    const DeviceProfile& profile_;
};

class Diagnostics {
public:
    Diagnostics(GaiaClient& client, const DeviceProfile& profile)
        : client_(client), profile_(profile) {}

    [[nodiscard]] Result get_api_version(std::uint16_t& value) {
        return read_u16("api_version_get", "API version", value);
    }
    [[nodiscard]] Result get_module_id(std::uint16_t& value) {
        return read_u16("module_id_get", "module id", value);
    }
    [[nodiscard]] Result get_application_version(std::string& value) {
        return read_text_field("application_version_get", "application version", value);
    }
    [[nodiscard]] Result get_device_name(std::string& value) {
        return read_text_field("device_name_get", "device name", value);
    }

    [[nodiscard]] Result get_rssi(std::int8_t& value) {
        if (!profile_.capabilities.diagnostics) {
            return detail::unsupported("diagnostics");
        }
        const auto command = profile_.command("rssi_get");
        if (!command) {
            return detail::command_missing("diagnostics", "rssi_get");
        }
        Frame response;
        Result result = client_.request(*command, {}, response);
        if (!result.ok()) {
            return result;
        }
        if (response.payload.empty()) {
            return Result::failure(StatusCode::ProtocolError, "RSSI response has no payload");
        }
        value = static_cast<std::int8_t>(response.payload.front());
        return Result::success();
    }

    [[nodiscard]] Result get_battery(std::uint8_t& value) {
        if (!profile_.capabilities.diagnostics) {
            return detail::unsupported("diagnostics");
        }
        const auto command = profile_.command("battery_get");
        if (!command) {
            return detail::command_missing("diagnostics", "battery_get");
        }
        Frame response;
        Result result = client_.request(*command, {}, response);
        if (!result.ok()) {
            return result;
        }
        if (response.payload.empty()) {
            return Result::failure(StatusCode::ProtocolError, "battery response has no payload");
        }
        value = response.payload.front();
        return Result::success();
    }

private:
    [[nodiscard]] Result read_u16(const char* key, const char* label, std::uint16_t& value) {
        if (!profile_.capabilities.diagnostics) {
            return detail::unsupported("diagnostics");
        }
        const auto command = profile_.command(key);
        if (!command) {
            return detail::command_missing("diagnostics", key);
        }
        Frame response;
        Result result = client_.request(*command, {}, response);
        if (!result.ok()) {
            return result;
        }
        if (response.payload.size() < 2) {
            return Result::failure(StatusCode::ProtocolError, std::string(label) + " response too short");
        }
        value = detail::read_be16(response.payload);
        return Result::success();
    }

    [[nodiscard]] Result read_text_field(const char* key, const char* label, std::string& value) {
        if (!profile_.capabilities.diagnostics) {
            return detail::unsupported("diagnostics");
        }
        const auto command = profile_.command(key);
        if (!command) {
            return detail::command_missing("diagnostics", key);
        }
        Frame response;
        Result result = client_.request(*command, {}, response);
        if (!result.ok()) {
            return result;
        }
        value = detail::read_text(response.payload);
        if (value.empty()) {
            return Result::failure(StatusCode::ProtocolError, std::string(label) + " response is empty");
        }
        return Result::success();
    }

    GaiaClient& client_;
    const DeviceProfile& profile_;
};

} // namespace opensoundctl

#endif // OPENSOUNDCTL_CAPABILITIES_HPP
