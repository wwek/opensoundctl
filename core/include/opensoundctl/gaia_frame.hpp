/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Clean-room GAIA framing. Byte layout follows the published constant names
 * (PACKET_HEADER_SIZE = 8, MAX_PACKET_PAYLOAD = 254, OFFS_COMMAND_ID_H/L,
 * FLAG_CHECK) and the public GAIA command/response semantics. No code from any
 * proprietary implementation is used.
 */
#ifndef OPENSOUNDCTL_GAIA_FRAME_HPP
#define OPENSOUNDCTL_GAIA_FRAME_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "opensoundctl/transport.hpp"

namespace opensoundctl {

inline constexpr std::size_t GAIA_PACKET_HEADER_SIZE = 8;
inline constexpr std::size_t GAIA_MAX_PACKET_PAYLOAD = 254;
/** Upper bound for a reassembled multi-frame payload (guards against unbounded growth). */
inline constexpr std::size_t GAIA_MAX_ASSEMBLED_PAYLOAD = 4096;

/** Header byte offsets (see docs/protocol_notes.md). */
inline constexpr std::size_t OFFS_VERSION = 0;
inline constexpr std::size_t OFFS_FLAGS = 1;
inline constexpr std::size_t OFFS_PAYLOAD_LEN_H = 2;
inline constexpr std::size_t OFFS_PAYLOAD_LEN_L = 3;
inline constexpr std::size_t OFFS_SEQUENCE_H = 4;
inline constexpr std::size_t OFFS_SEQUENCE_L = 5;
inline constexpr std::size_t OFFS_COMMAND_ID_H = 6;
inline constexpr std::size_t OFFS_COMMAND_ID_L = 7;

// High nibble: protocol version 1; low nibble: reserved (0).
inline constexpr Byte GAIA_VERSION = 0x10;
inline constexpr Byte GAIA_FLAG_COMMAND = 0x00;
inline constexpr Byte GAIA_FLAG_RESPONSE = 0x80;
inline constexpr Byte FLAG_CHECK = 0x40;
/** Set on all but the last frame of a segmented payload (GAIA extension). */
inline constexpr Byte FLAG_MORE = 0x01;
inline constexpr Byte GAIA_DIRECTION_MASK = 0x80;

enum class FrameError {
    Ok,
    PayloadTooLarge,
    InvalidVersion,
    Truncated,
    LengthMismatch,
    BadChecksum,
    UnexpectedTrailingBytes
};

[[nodiscard]] const char* frame_error_name(FrameError error) noexcept;

/** Eight bit additive checksum over all header bytes and payload bytes. */
[[nodiscard]] Byte gaia_checksum(const Byte* data, std::size_t length) noexcept;

struct Frame {
    Byte version{GAIA_VERSION};
    Byte flags{GAIA_FLAG_COMMAND};
    std::uint16_t sequence{0};
    std::uint16_t command{0};
    Bytes payload;
};

/** Serialize one GAIA packet. The checksum byte is appended when FLAG_CHECK is set. */
[[nodiscard]] FrameError build_frame(const Frame& frame, Bytes& out);
/** Parse one GAIA packet from the front of `data`.
 * `consumed`, when non-null, is the valid frame length on `Ok` and
 * `UnexpectedTrailingBytes` (the latter means a complete frame was parsed and
 * the remaining bytes belong to later frames). It stays zero on error paths.
 */
[[nodiscard]] FrameError parse_frame(const Bytes& data, Frame& frame,
                                     std::size_t* consumed = nullptr);
/** Convenience helper: a command frame with FLAG_CHECK set. */
[[nodiscard]] FrameError build_command_frame(std::uint16_t sequence, std::uint16_t command,
                                             const Bytes& payload, Bytes& out);
/** Split a large payload into transport-sized chunks (max 254 payload bytes). */
[[nodiscard]] std::vector<Bytes> segment_payload(const Bytes& payload,
                                                  std::size_t max_chunk = GAIA_MAX_PACKET_PAYLOAD);

/** Reassembles payload chunks carried by consecutive frames of one command. */
class PayloadAssembler {
public:
    void reset() {
        chunks_.clear();
        bytes_ = 0;
    }
    [[nodiscard]] std::size_t pending_chunks() const noexcept { return chunks_.size(); }
    [[nodiscard]] std::size_t pending_bytes() const noexcept { return bytes_; }
    /** Add one frame's payload; returns the complete payload on the final flag.
     * Callers must enforce `GAIA_MAX_ASSEMBLED_PAYLOAD` before adding a chunk.
     */
    [[nodiscard]] std::optional<Bytes> add(const Frame& frame);

private:
    std::vector<Bytes> chunks_;
    std::size_t bytes_{0};
};

} // namespace opensoundctl

#endif // OPENSOUNDCTL_GAIA_FRAME_HPP
