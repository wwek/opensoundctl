/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "opensoundctl/gaia_client.hpp"

#include <chrono>
#include <optional>
#include <utility>

namespace opensoundctl {

Result GaiaClient::request(const std::uint16_t command, const Bytes& payload, Frame& response,
                           const std::chrono::milliseconds timeout, const unsigned attempts) {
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
    const unsigned attempts_total = attempts == 0 ? 1U : attempts;
    for (unsigned attempt = 0; attempt < attempts_total; ++attempt) {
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

            // Keep unparsed bytes in buffer_ across reads: one read may carry a
            // partial frame, exactly one frame, or several concatenated frames.
            bool progressed = false;
            while (!buffer_.empty()) {
                Frame parsed;
                std::size_t consumed = 0;
                const FrameError parse_error = parse_frame(buffer_, parsed, &consumed);
                if (parse_error == FrameError::Truncated) {
                    break; // wait for the rest of this frame
                }
                if (parse_error == FrameError::PayloadTooLarge ||
                    parse_error == FrameError::BadChecksum ||
                    parse_error == FrameError::InvalidVersion ||
                    parse_error == FrameError::LengthMismatch) {
                    // Genuinely invalid frame: drop one byte and resynchronise.
                    buffer_.erase(buffer_.begin());
                    assembler_.reset();
                    pending_segment_command_ = 0;
                    last_error = Result::failure(StatusCode::ProtocolError, frame_error_name(parse_error));
                    progressed = true;
                    continue;
                }

                // Ok / UnexpectedTrailingBytes both mean a complete, checksum-valid
                // frame at the front. Consume exactly that frame; trailing bytes stay
                // in buffer_ and are parsed on the next iteration.
                buffer_.erase(buffer_.begin(),
                              buffer_.begin() + static_cast<std::ptrdiff_t>(consumed));
                progressed = true;
                Frame effective = std::move(parsed);

                // Runtime reassembly of segmented payloads (FLAG_MORE).
                if (assembler_.pending_chunks() != 0 && effective.command != pending_segment_command_) {
                    assembler_.reset(); // stale segments from another command
                    pending_segment_command_ = 0;
                }
                if ((effective.flags & FLAG_MORE) != 0 || assembler_.pending_chunks() != 0) {
                    if (assembler_.pending_bytes() + effective.payload.size() >
                        GAIA_MAX_ASSEMBLED_PAYLOAD) {
                        assembler_.reset();
                        pending_segment_command_ = 0;
                        last_error = Result::failure(StatusCode::ProtocolError,
                                                     "segmented payload too large");
                        continue;
                    }
                    pending_segment_command_ = effective.command;
                    std::optional<Bytes> complete = assembler_.add(effective);
                    if (!complete) {
                        continue; // more segments expected
                    }
                    effective.payload = std::move(*complete);
                    effective.flags = static_cast<Byte>(effective.flags &
                                                        static_cast<Byte>(~FLAG_MORE));
                }
                pending_segment_command_ = 0;

                const bool is_response = (effective.flags & GAIA_DIRECTION_MASK) != 0;
                const bool sequence_matches = effective.sequence == this_sequence ||
                                              effective.sequence == 0;
                if (is_response && effective.command == command && sequence_matches) {
                    response = std::move(effective);
                    return Result::success();
                }
                if (event_handler_) {
                    event_handler_(effective);
                }
            }
            if (!progressed && read_status != TransportStatus::Ok &&
                std::chrono::steady_clock::now() >= deadline) {
                break;
            }
        }
    }
    return last_error;
}

} // namespace opensoundctl
