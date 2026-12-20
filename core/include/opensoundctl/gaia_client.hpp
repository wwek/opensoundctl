/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef OPENSOUNDCTL_GAIA_CLIENT_HPP
#define OPENSOUNDCTL_GAIA_CLIENT_HPP

#include <chrono>
#include <cstdint>
#include <functional>
#include <utility>

#include "opensoundctl/gaia_frame.hpp"
#include "opensoundctl/result.hpp"
#include "opensoundctl/transport.hpp"

namespace opensoundctl {

/** Synchronous GAIA request/response client over an injected ITransport.
 * Single-threaded by design; retry and timeout are per request.
 */
class GaiaClient {
public:
    using EventHandler = std::function<void(const Frame&)>;

    explicit GaiaClient(ITransport& transport) : transport_(transport) {}

    void set_event_handler(EventHandler handler) { event_handler_ = std::move(handler); }
    /** Drop partially received frames and any in-progress segmented payload. */
    void reset_stream() {
        buffer_.clear();
        assembler_.reset();
        pending_segment_command_ = 0;
    }

    /** Send one request and wait for its response.
     * `attempts` is the total number of send attempts (minimum 1); the default 2
     * means the first attempt plus one retry after a timeout.
     */
    [[nodiscard]] Result request(std::uint16_t command, const Bytes& payload, Frame& response,
                                 std::chrono::milliseconds timeout = std::chrono::milliseconds{1000},
                                 unsigned attempts = 2);

    [[nodiscard]] std::uint16_t next_sequence() const noexcept { return next_sequence_; }

private:
    ITransport& transport_;
    EventHandler event_handler_;
    Bytes buffer_;
    PayloadAssembler assembler_;
    std::uint16_t pending_segment_command_{0};
    std::uint16_t next_sequence_{0};
};

} // namespace opensoundctl

#endif // OPENSOUNDCTL_GAIA_CLIENT_HPP
