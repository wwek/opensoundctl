/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef OPENSOUNDCTL_RFCOMM_TRANSPORT_HPP
#define OPENSOUNDCTL_RFCOMM_TRANSPORT_HPP

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "opensoundctl/transport.hpp"

namespace opensoundctl::cli {

/** Linux RFCOMM SPP transport. Platform code lives outside the core library. */
class RfcommTransport final : public ITransport {
public:
    explicit RfcommTransport(std::string address, std::uint8_t channel = 1);
    ~RfcommTransport() override { close(); }

    TransportStatus open() override;
    void close() override;
    [[nodiscard]] bool is_open() const noexcept override { return fd_ >= 0; }
    TransportStatus write(const Bytes& data) override;
    TransportStatus read(Bytes& out, std::chrono::milliseconds timeout) override;
    void set_notification(Notification callback) override { notification_ = std::move(callback); }

    [[nodiscard]] const std::string& address() const noexcept { return address_; }

private:
    std::string address_;
    std::uint8_t channel_;
    int fd_{-1};
    Notification notification_;
};

/** Parse "AA:BB:CC:DD:EE:FF" (or dash-separated) into six bytes. */
[[nodiscard]] bool parse_mac(const std::string& text, std::uint8_t out[6]) noexcept;

/** Enumerate local hci adapters via sysfs; returns false when Bluetooth is unavailable. */
[[nodiscard]] bool list_adapters(std::string& report);

/** Best-effort discovery of already trusted/paired addresses from BlueZ cache paths. */
[[nodiscard]] std::vector<std::string> list_known_devices();

} // namespace opensoundctl::cli

#endif // OPENSOUNDCTL_RFCOMM_TRANSPORT_HPP
