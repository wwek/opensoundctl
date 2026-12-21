/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "rfcomm_transport.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

namespace opensoundctl::cli {

namespace {

constexpr int kAfBluetooth = 31;
constexpr int kBtprotoRfcomm = 3;

struct RfcommAddress {
    sa_family_t family;
    std::uint8_t address[6];
    std::uint8_t channel;
    std::uint8_t padding[7];
};

int hex_digit(char c) noexcept {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

std::string read_file(const std::filesystem::path& path) {
    std::ifstream stream(path);
    std::string text;
    if (stream.is_open()) {
        std::getline(stream, text);
    }
    return text;
}

} // namespace

bool parse_mac(const std::string& text, std::uint8_t out[6]) noexcept {
    if (text.size() != 17) {
        return false;
    }
    for (std::size_t i = 0; i < 6; ++i) {
        const std::size_t offset = i * 3;
        if (i < 5 && text[offset + 2] != ':' && text[offset + 2] != '-') {
            return false;
        }
        const int high = hex_digit(text[offset]);
        const int low = hex_digit(text[offset + 1]);
        if (high < 0 || low < 0) {
            return false;
        }
        out[i] = static_cast<std::uint8_t>((high << 4) | low);
    }
    return true;
}

bool list_adapters(std::string& report) {
    report.clear();
    const std::filesystem::path root("/sys/class/bluetooth");
    std::error_code error;
    if (!std::filesystem::is_directory(root, error)) {
        report = "no Bluetooth subsystem found at /sys/class/bluetooth";
        return false;
    }
    std::vector<std::filesystem::path> adapters;
    for (const auto& entry : std::filesystem::directory_iterator(root, error)) {
        const std::string name = entry.path().filename().string();
        if (name.rfind("hci", 0) == 0) {
            adapters.push_back(entry.path());
        }
    }
    if (error || adapters.empty()) {
        report = "no Bluetooth adapter found (no hci device in /sys/class/bluetooth)";
        return false;
    }
    std::sort(adapters.begin(), adapters.end());
    for (const auto& adapter : adapters) {
        std::string address = read_file(adapter / "address");
        if (address.empty()) {
            address = "unknown";
        }
        report += adapter.filename().string() + " " + address + "\n";
    }
    return true;
}

std::vector<std::string> list_known_devices() {
    std::vector<std::string> devices;
    std::error_code error;
    const std::filesystem::path root("/var/lib/bluetooth");
    if (!std::filesystem::is_directory(root, error)) {
        return devices;
    }
    for (const auto& adapter : std::filesystem::directory_iterator(root, error)) {
        if (!adapter.is_directory(error)) {
            continue;
        }
        for (const auto& device : std::filesystem::directory_iterator(adapter.path(), error)) {
            const std::string name = device.path().filename().string();
            std::uint8_t address[6]{};
            if (name.size() == 17 && parse_mac(name, address)) {
                devices.push_back(name);
            }
        }
    }
    std::sort(devices.begin(), devices.end());
    devices.erase(std::unique(devices.begin(), devices.end()), devices.end());
    return devices;
}

RfcommTransport::RfcommTransport(std::string address, const std::uint8_t channel)
    : address_(std::move(address)), channel_(channel) {}

TransportStatus RfcommTransport::open() {
    if (fd_ >= 0) {
        return TransportStatus::Ok;
    }
    std::uint8_t remote[6]{};
    if (!parse_mac(address_, remote)) {
        return TransportStatus::Error;
    }
    fd_ = ::socket(kAfBluetooth, SOCK_STREAM, kBtprotoRfcomm);
    if (fd_ < 0) {
        return TransportStatus::Error;
    }
    RfcommAddress local{};
    local.family = static_cast<sa_family_t>(kAfBluetooth);
    local.channel = 0; // let the kernel choose a local RFCOMM channel
    if (::bind(fd_, reinterpret_cast<const sockaddr*>(&local), sizeof(local)) < 0) {
        close();
        return TransportStatus::Error;
    }
    RfcommAddress peer{};
    peer.family = static_cast<sa_family_t>(kAfBluetooth);
    std::copy(std::begin(remote), std::end(remote), std::begin(peer.address));
    peer.channel = channel_;
    if (::connect(fd_, reinterpret_cast<const sockaddr*>(&peer), sizeof(peer)) < 0) {
        close();
        return TransportStatus::Error;
    }
    return TransportStatus::Ok;
}

void RfcommTransport::close() {
    if (fd_ >= 0) {
        ::shutdown(fd_, SHUT_RDWR);
        ::close(fd_);
        fd_ = -1;
    }
}

TransportStatus RfcommTransport::write(const Bytes& data) {
    if (fd_ < 0) {
        return TransportStatus::Closed;
    }
    std::size_t written = 0;
    while (written < data.size()) {
        const ssize_t count = ::send(fd_, data.data() + written, data.size() - written, 0);
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            return TransportStatus::Error;
        }
        if (count == 0) {
            return TransportStatus::Error;
        }
        written += static_cast<std::size_t>(count);
    }
    return TransportStatus::Ok;
}

TransportStatus RfcommTransport::read(Bytes& out, const std::chrono::milliseconds timeout) {
    out.clear();
    if (fd_ < 0) {
        return TransportStatus::Closed;
    }
    pollfd descriptor{};
    descriptor.fd = fd_;
    descriptor.events = POLLIN;
    const int wait = static_cast<int>(std::min<std::int64_t>(
        static_cast<std::int64_t>(timeout.count()), 2147483647LL));
    const int ready = ::poll(&descriptor, 1, wait);
    if (ready == 0) {
        return TransportStatus::Timeout;
    }
    if (ready < 0) {
        return errno == EINTR ? TransportStatus::Timeout : TransportStatus::Error;
    }
    std::array<Byte, 4096> buffer{};
    const ssize_t count = ::recv(fd_, buffer.data(), buffer.size(), 0);
    if (count < 0) {
        return errno == EINTR ? TransportStatus::Timeout : TransportStatus::Error;
    }
    if (count == 0) {
        return TransportStatus::Closed;
    }
    out.assign(buffer.begin(), buffer.begin() + count);
    if (notification_) {
        notification_(out);
    }
    return TransportStatus::Ok;
}

} // namespace opensoundctl::cli
