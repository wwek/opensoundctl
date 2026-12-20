/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef OPENSOUNDCTL_PROFILE_HPP
#define OPENSOUNDCTL_PROFILE_HPP

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace opensoundctl {

struct MatchRule {
    std::vector<std::string> name_prefixes;
    std::vector<std::string> service_uuids;
    std::optional<std::uint16_t> vendor_id;
};

struct CapabilitySet {
    bool volume{false};
    bool eq{false};
    bool user_eq{false};
    bool bass_boost{false};
    bool enhancement_3d{false};
    bool source{false};
    bool subwoofer{false};
    bool safety_mode{false};
    bool diagnostics{false};
};

struct VolumeSpec {
    std::uint8_t min{1};
    std::uint8_t max{31};
    std::uint8_t step{1};
};

/** Device profile data: matching rules, capabilities and command overrides. */
struct DeviceProfile {
    std::string id;
    std::string display_name;
    MatchRule match;
    CapabilitySet capabilities;
    VolumeSpec volume;
    std::map<std::string, std::uint16_t> commands;
    std::map<std::string, std::uint8_t> eq_styles;
    std::map<std::string, std::uint8_t> sources;
    std::string notes;

    [[nodiscard]] bool has_command(const std::string& key) const {
        return commands.find(key) != commands.end();
    }
    [[nodiscard]] std::optional<std::uint16_t> command(const std::string& key) const {
        const auto it = commands.find(key);
        if (it == commands.end()) {
            return std::nullopt;
        }
        return it->second;
    }
};

} // namespace opensoundctl

#endif // OPENSOUNDCTL_PROFILE_HPP
