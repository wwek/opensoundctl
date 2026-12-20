/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "opensoundctl/gaia_client.hpp"

#include <chrono>

namespace opensoundctl {

Result GaiaClient::request(const std::uint16_t command, const Bytes& payload, Frame& response,
                           const std::chrono::milliseconds timeout, const unsigned retries) {
    if (!transport_.is_open()) {
        return Result::failure(StatusCode::NotConnected, "transport is not open");
    }
    const std::uint16_t this_sequence = next_sequence_++;
    Bytes outgoing;
    const FrameError build_error = build_command_frame(this_sequence, command, payload, outgoing);
    if (build_error != FrameError::Ok) {
        return Result::failure(StatusCode::ProtocolError, frame_error_name(build_error));
    }

    Result last_error = Result::failure(StatusCode::Timeout, "no response from device");
    const unsigned attempts = retries == 0 ? 1U : retries;
    for (unsigned attempt = 0; attempt < attempts; ++attempt) {
        const TransportStatus write_status = transport_.write(outgoing);
        if (write_status != TransportStatus::Ok) {
            return Result::failure(StatusCode::IoError, "GAIA write failed");
        }
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        for (;;) {
            const auto now = std::chrono::steady_clock::now();
            if (now >= deadline) {
                break;
            }
            const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now);
            Bytes chunk;
            const TransportStatus read_status = transport_.read(chunk, remaining);
            if (read_status == TransportStatus::Ok && !chunk.empty()) {
                buffer_.insert(buffer_.end(), chunk.begin(), chunk.end());
            } else if (read_status == TransportStatus::Closed) {
                return Result::failure(StatusCode::IoError, "transport closed during request");
            }
            bool progressed = false;
            while (!buffer_.empty()) {
                Frame parsed;
                std::size_t consumed = 0;
                const FrameError parse_error = parse_frame(buffer_, parsed, &consumed);
                if (parse_error == FrameError::Truncated) {
                    break;
                }
                if (parse_error != FrameError::Ok) {
                    // Drop one byte to resynchronise after a corrupt packet.
                    buffer_.erase(buffer_.begin());
                    last_error = Result::failure(StatusCode::ProtocolError, frame_error_name(parse_error));
                    progressed = true;
                    continue;
                }
                buffer_.erase(buffer_.begin(),
                              buffer_.begin() + static_cast<std::ptrdiff_t>(consumed));
                progressed = true;
                const bool is_response = (parsed.flags & GAIA_DIRECTION_MASK) != 0;
                const bool sequence_matches = parsed.sequence == this_sequence || parsed.sequence == 0;
                if (is_response && parsed.command == command && sequence_matches) {
                    response = parsed;
                    return Result::success();
                }
                if (event_handler_) {
                    event_handler_(parsed);
                }
            }
            if (!progressed && read_status != TransportStatus::Ok) {
                if (std::chrono::steady_clock::now() >= deadline) {
                    break;
                }
            }
        }
    }
    return last_error;
}

} // namespace opensoundctl
