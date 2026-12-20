/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef OPENSOUNDCTL_TEST_SUPPORT_HPP
#define OPENSOUNDCTL_TEST_SUPPORT_HPP

#include <chrono>
#include <cstdio>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

#include "opensoundctl/gaia_frame.hpp"
#include "opensoundctl/transport.hpp"

#define OSCTL_CHECK(expression) \
    ::opensoundctl::test::require((expression), #expression, __FILE__, __LINE__)

namespace opensoundctl::test {

inline void require(const bool condition, const char* expression, const char* file, const int line) {
    if (!condition) {
        std::cerr << file << ':' << line << ": check failed: " << expression << '\n';
        throw std::runtime_error("test check failed");
    }
}

inline int run(int (*body)()) {
    try {
        return body();
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}

class MockTransport final : public ITransport {
public:
    using ReadHook = std::function<TransportStatus(Bytes&, std::chrono::milliseconds)>;

    TransportStatus open() override {
        opened_ = true;
        return TransportStatus::Ok;
    }
    void close() override { opened_ = false; }
    [[nodiscard]] bool is_open() const override { return opened_; }

    TransportStatus write(const Bytes& data) override {
        written.push_back(data);
        if (fail_write_) {
            return TransportStatus::Error;
        }
        return TransportStatus::Ok;
    }

    TransportStatus read(Bytes& out, std::chrono::milliseconds timeout) override {
        if (read_hook_) {
            return read_hook_(out, timeout);
        }
        if (!opened_) {
            return TransportStatus::Closed;
        }
        if (incoming.empty()) {
            return TransportStatus::Timeout;
        }
        out = incoming.front();
        incoming.erase(incoming.begin());
        return TransportStatus::Ok;
    }

    void set_notification(Notification callback) override { notification_ = std::move(callback); }

    void push_rx(const Bytes& bytes) { incoming.push_back(bytes); }
    void push_frame(const Frame& frame) {
        Bytes bytes;
        if (build_frame(frame, bytes) != FrameError::Ok) {
            throw std::runtime_error("cannot build mock frame");
        }
        push_rx(bytes);
    }
    void deliver_notification(const Bytes& bytes) {
        if (notification_) {
            notification_(bytes);
        }
    }
    void fail_next_write() { fail_write_ = true; }
    void set_read_hook(ReadHook hook) { read_hook_ = std::move(hook); }

    std::vector<Bytes> incoming;
    std::vector<Bytes> written;

private:
    bool opened_{false};
    bool fail_write_{false};
    Notification notification_;
    ReadHook read_hook_;
};

inline Frame make_response(const std::uint16_t sequence, const std::uint16_t command,
                           const Bytes& payload) {
    Frame frame;
    frame.flags = GAIA_FLAG_RESPONSE | FLAG_CHECK;
    frame.sequence = sequence;
    frame.command = command;
    frame.payload = payload;
    return frame;
}

inline Bytes make_response_bytes(const std::uint16_t sequence, const std::uint16_t command,
                                 const Bytes& payload) {
    Bytes encoded;
    if (build_frame(make_response(sequence, command, payload), encoded) != FrameError::Ok) {
        throw std::runtime_error("cannot build mock response");
    }
    return encoded;
}

} // namespace opensoundctl::test

#endif // OPENSOUNDCTL_TEST_SUPPORT_HPP
