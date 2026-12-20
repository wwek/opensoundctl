/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef OPENSOUNDCTL_REGISTRY_HPP
#define OPENSOUNDCTL_REGISTRY_HPP

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "opensoundctl/profile.hpp"
#include "opensoundctl/result.hpp"

namespace opensoundctl {

/** Loads JSON profiles and matches discovered devices to them. */
class ProfileRegistry {
public:
    ProfileRegistry() = default;

    [[nodiscard]] Result load_directory(const std::filesystem::path& directory);
    [[nodiscard]] Result load_file(const std::filesystem::path& file);

    [[nodiscard]] const std::vector<DeviceProfile>& profiles() const noexcept { return profiles_; }

    /** Return the best matching profile by advertised name, SPP UUID and vendor id. */
    [[nodiscard]] std::optional<DeviceProfile> match(const std::string& device_name,
                                                     const std::vector<std::string>& service_uuids,
                                                     const std::optional<std::uint16_t>& vendor_id) const;

    [[nodiscard]] const DeviceProfile* find(const std::string& id) const;

private:
    std::vector<DeviceProfile> profiles_;
};

/** Default profile directory compiled into the binaries (override at runtime). */
[[nodiscard]] std::filesystem::path default_profile_directory();

/** Parse a single profile JSON document (used by load_file and tests). */
[[nodiscard]] Result parse_profile_json(const std::string& text, DeviceProfile& out);

} // namespace opensoundctl

#endif // OPENSOUNDCTL_REGISTRY_HPP
