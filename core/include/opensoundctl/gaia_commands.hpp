/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * GAIA command identifiers with explicit provenance. Device-specific deviations
 * live in profile override tables, never in transport or capability code.
 *
 * Source categories used below:
 *   [CSR 公开规范]  fixed value published in the public CSR GAIA command set;
 *   [参考 jar 字符串]  symbol name present in the reference jar string dump
 *                   (that dump contains names only, not numeric values);
 *   [待真机验证]    numeric value is a community/profile clue, not a captured
 *                   value from a real device.
 *
 * No numeric value in this table is claimed to be device-verified. The former
 * 0x0013-0x0016 "user EQ" IDs had no citable source and conflict with the
 * project profile (user EQ is 538/539 = 0x21A/0x21B, matching the reference
 * class name UserEQ0x21A); they are removed. The string dump has
 * GET_USER_EQ_CONTROL_GROUP but exposes no value for it, so it is absent here.
 */
#ifndef OPENSOUNDCTL_GAIA_COMMANDS_HPP
#define OPENSOUNDCTL_GAIA_COMMANDS_HPP

#include <cstdint>

namespace opensoundctl::gaia {

// [参考 jar 字符串名 / 待真机验证数值] 与 profile json 的 0/1/2 一致。
inline constexpr std::uint16_t GET_API_VERSION = 0x0000;
inline constexpr std::uint16_t GET_MODULE_ID = 0x0001;
inline constexpr std::uint16_t GET_APPLICATION_VERSION = 0x0002;
// [参考 jar 字符串名 / 待真机验证数值] 未列入 profile 覆写表。
inline constexpr std::uint16_t SET_RAW = 0x0003;
inline constexpr std::uint16_t GET_RAW = 0x0004;
inline constexpr std::uint16_t SET_LED = 0x0005;
inline constexpr std::uint16_t GET_LED = 0x0006;
inline constexpr std::uint16_t SET_TONE = 0x0007;
inline constexpr std::uint16_t GET_TONE = 0x0008;
inline constexpr std::uint16_t SET_DEFAULT_VOLUME = 0x0009;
inline constexpr std::uint16_t GET_DEFAULT_VOLUME = 0x000A;
inline constexpr std::uint16_t FACTORY_DEFAULT_RESET = 0x000B;
// [参考 jar 字符串名 / 待真机验证数值] profile volume_change = 12。
inline constexpr std::uint16_t CHANGE_VOLUME = 0x000C;
// [参考 jar 字符串名 / 待真机验证数值] 未列入 profile 覆写表。
inline constexpr std::uint16_t DEVICE_RESET = 0x000D;
inline constexpr std::uint16_t POWER_OFF = 0x000E;
inline constexpr std::uint16_t SET_DEVICE_NAME = 0x000F;
// [参考 jar 字符串名 / 待真机验证数值] profile device_name_get = 16。
inline constexpr std::uint16_t GET_DEVICE_NAME = 0x0010;
// [参考 jar 字符串名 / 待真机验证数值] profile eq_set = 17 / eq_get = 18。
inline constexpr std::uint16_t SET_EQ_CONTROL = 0x0011;
inline constexpr std::uint16_t GET_EQ_CONTROL = 0x0012;
// 0x0013-0x0016 已删除：参考 jar 字符串顺序中此处是 bass boost / 3D enhancement，
// 而用户 EQ 的实际路径为 profile 中的 0x21A/0x21B，无可靠数值出处。
// [参考 jar 字符串名 / 待真机验证数值] profile bass_boost_set = 23 / get = 24。
inline constexpr std::uint16_t SET_BASS_BOOST = 0x0017;
inline constexpr std::uint16_t GET_BASS_BOOST = 0x0018;
// [参考 jar 字符串名 / 待真机验证数值] profile enhancement_3d_set = 25 / get = 26。
inline constexpr std::uint16_t SET_3D_ENHANCEMENT = 0x0019;
inline constexpr std::uint16_t GET_3D_ENHANCEMENT = 0x001A;
// [参考 jar 字符串名 / 待真机验证数值] profile eq_switch = 27。
inline constexpr std::uint16_t SWITCH_EQ = 0x001B;
// [参考 jar 字符串名 / 待真机验证数值] profile rssi_get = 28 / battery_get = 29。
inline constexpr std::uint16_t GET_CURRENT_RSSI = 0x001C;
inline constexpr std::uint16_t GET_CURRENT_BATTERY = 0x001D;

// [CSR 公开规范] GAIA vendor id; 参考 jar 字符串只有 VENDOR_CSR 常量名，无数值。
inline constexpr std::uint16_t VENDOR_CSR = 0xFF00;

} // namespace opensoundctl::gaia

#endif // OPENSOUNDCTL_GAIA_COMMANDS_HPP
