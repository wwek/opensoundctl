/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "opensoundctl/registry.hpp"

#include <string>

#include "test_support.hpp"

using namespace opensoundctl;
using namespace opensoundctl::test;

namespace {

int body() {
    ProfileRegistry registry;
    const Result loaded = registry.load_directory(default_profile_directory());
    OSCTL_CHECK(loaded.ok());
    OSCTL_CHECK(registry.profiles().size() >= 1);
    const DeviceProfile* profile = registry.find("soundbar_2014_spp");
    OSCTL_CHECK(profile != nullptr);
    OSCTL_CHECK(profile->capabilities.volume);
    OSCTL_CHECK(profile->capabilities.subwoofer);
    OSCTL_CHECK(profile->volume.min == 1);
    OSCTL_CHECK(profile->volume.max == 31);
    OSCTL_CHECK(profile->command("trace_get").value_or(0) == 0x0816);
    OSCTL_CHECK(profile->command("volume_change").value_or(0) == 0x000C);
    OSCTL_CHECK(registry.find("does_not_exist") == nullptr);

    const std::string spp = "00001101-0000-1000-8000-00805F9B34FB";
    OSCTL_CHECK(registry.match("SoundBar", {spp}, std::nullopt).has_value());
    OSCTL_CHECK(registry.match("Other Speaker", {spp}, std::nullopt) == std::nullopt);
    OSCTL_CHECK(registry.match("SoundBar", {}, std::nullopt) == std::nullopt);

    DeviceProfile parsed;
    OSCTL_CHECK(parse_profile_json("{\"id\":\"x\"}", parsed).ok());
    OSCTL_CHECK(parse_profile_json("{not json}", parsed).code == StatusCode::InvalidArgument);
    OSCTL_CHECK(parse_profile_json("[]", parsed).code == StatusCode::InvalidArgument);
    OSCTL_CHECK(parse_profile_json("{\"id\":\"x\",\"commands\":{\"a\":70000}}", parsed).code ==
                StatusCode::InvalidArgument);

    ProfileRegistry empty;
    OSCTL_CHECK(empty.load_directory("/no/such/directory").code == StatusCode::NotFound);
    std::cout << "test_profile: profile loading, matching and validation OK\n";
    return 0;
}

} // namespace

int main() { return run(body); }
