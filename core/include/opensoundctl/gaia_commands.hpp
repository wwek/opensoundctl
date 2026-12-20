/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * GAIA standard command identifiers. The symbolic families follow the public
 * CSR GAIA command set; device-specific deviations live in profile override
 * tables, never in transport or capability code.
 */
#ifndef OPENSOUNDCTL_GAIA_COMMANDS_HPP
#define OPENSOUNDCTL_GAIA_COMMANDS_HPP

#include <cstdint>

namespace opensoundctl::gaia {

inline constexpr std::uint16_t GET_API_VERSION = 0x0000;
inline constexpr std::uint16_t GET_MODULE_ID = 0x0001;
inline constexpr std::uint16_t GET_APPLICATION_VERSION = 0x0002;
inline constexpr std::uint16_t SET_RAW = 0x0003;
inline constexpr std::uint16_t GET_RAW = 0x0004;
inline constexpr std::uint16_t SET_LED = 0x0005;
inline constexpr std::uint16_t GET_LED = 0x0006;
inline constexpr std::uint16_t SET_TONE = 0x0007;
inline constexpr std::uint16_t GET_TONE = 0x0008;
inline constexpr std::uint16_t SET_DEFAULT_VOLUME = 0x0009;
inline constexpr std::uint16_t GET_DEFAULT_VOLUME = 0x000A;
inline constexpr std::uint16_t FACTORY_DEFAULT_RESET = 0x000B;
inline constexpr std::uint16_t CHANGE_VOLUME = 0x000C;
inline constexpr std::uint16_t DEVICE_RESET = 0x000D;
inline constexpr std::uint16_t POWER_OFF = 0x000E;
inline constexpr std::uint16_t SET_DEVICE_NAME = 0x000F;
inline constexpr std::uint16_t GET_DEVICE_NAME = 0x0010;
inline constexpr std::uint16_t SET_EQ_CONTROL = 0x0011;
inline constexpr std::uint16_t GET_EQ_CONTROL = 0x0012;
inline constexpr std::uint16_t SET_USER_EQ_CONTROL = 0x0013;
inline constexpr std::uint16_t GET_USER_EQ_CONTROL = 0x0014;
inline constexpr std::uint16_t SET_USER_EQ_CONTROL_GROUP = 0x0015;
inline constexpr std::uint16_t GET_USER_EQ_CONTROL_GROUP = 0x0016;
inline constexpr std::uint16_t SET_BASS_BOOST = 0x0017;
inline constexpr std::uint16_t GET_BASS_BOOST = 0x0018;
inline constexpr std::uint16_t SET_3D_ENHANCEMENT = 0x0019;
inline constexpr std::uint16_t GET_3D_ENHANCEMENT = 0x001A;
inline constexpr std::uint16_t SWITCH_EQ = 0x001B;
inline constexpr std::uint16_t GET_CURRENT_RSSI = 0x001C;
inline constexpr std::uint16_t GET_CURRENT_BATTERY = 0x001D;

// Vendor extension range. DFU commands are intentionally not implemented here.
inline constexpr std::uint16_t VENDOR_CSR = 0xFF00;
inline constexpr std::uint16_t VENDOR_SPECIFIC = 0xFF01;
inline constexpr std::uint16_t GAIA_COMMAND_INVALID = 0xFFFF;

} // namespace opensoundctl::gaia

#endif // OPENSOUNDCTL_GAIA_COMMANDS_HPP
