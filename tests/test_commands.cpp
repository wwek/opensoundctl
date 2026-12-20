/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "opensoundctl/gaia_commands.hpp"

#include <array>
#include <set>

#include "opensoundctl/gaia_frame.hpp"
#include "test_support.hpp"

using namespace opensoundctl;
using namespace opensoundctl::test;

namespace {

int body() {
    const std::array<std::uint16_t, 26> ids = {
        gaia::GET_API_VERSION, gaia::GET_MODULE_ID, gaia::GET_APPLICATION_VERSION,
        gaia::SET_RAW, gaia::GET_RAW, gaia::SET_LED, gaia::GET_LED, gaia::SET_TONE,
        gaia::GET_TONE, gaia::SET_DEFAULT_VOLUME, gaia::GET_DEFAULT_VOLUME,
        gaia::FACTORY_DEFAULT_RESET, gaia::CHANGE_VOLUME, gaia::DEVICE_RESET,
        gaia::POWER_OFF, gaia::SET_DEVICE_NAME, gaia::GET_DEVICE_NAME,
        gaia::SET_EQ_CONTROL, gaia::GET_EQ_CONTROL, gaia::SET_USER_EQ_CONTROL,
        gaia::GET_USER_EQ_CONTROL, gaia::SET_USER_EQ_CONTROL_GROUP,
        gaia::GET_USER_EQ_CONTROL_GROUP, gaia::SET_BASS_BOOST, gaia::GET_BASS_BOOST,
        gaia::SET_3D_ENHANCEMENT
    };
    std::set<std::uint16_t> unique(ids.begin(), ids.end());
    OSCTL_CHECK(unique.size() == ids.size());
    OSCTL_CHECK(gaia::GET_EQ_CONTROL == 0x0012);
    OSCTL_CHECK(gaia::GET_BASS_BOOST == 0x0018);
    OSCTL_CHECK(gaia::VENDOR_CSR == 0xFF00);

    for (const std::uint16_t id : ids) {
        Bytes encoded;
        OSCTL_CHECK(build_command_frame(7, id, {0x01}, encoded) == FrameError::Ok);
        Frame decoded;
        std::size_t consumed = 0;
        OSCTL_CHECK(parse_frame(encoded, decoded, &consumed) == FrameError::Ok);
        OSCTL_CHECK(consumed == encoded.size());
        OSCTL_CHECK(decoded.command == id);
        OSCTL_CHECK(decoded.sequence == 7);
        OSCTL_CHECK(decoded.flags == (GAIA_FLAG_COMMAND | FLAG_CHECK));
        OSCTL_CHECK(decoded.payload == Bytes{0x01});
    }
    std::cout << "test_commands: standard command IDs and command frame roundtrip OK\n";
    return 0;
}

} // namespace

int main() { return run(body); }
