/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "opensoundctl/gaia_frame.hpp"

#include <algorithm>
#include <numeric>

namespace opensoundctl {

namespace {

void append_be16(Bytes& out, std::uint16_t value) {
    out.push_back(static_cast<Byte>((value >> 8) & 0xFFU));
    out.push_back(static_cast<Byte>(value & 0xFFU));
}

} // namespace

const char* frame_error_name(FrameError error) noexcept {
    switch (error) {
        case FrameError::Ok: return "ok";
        case FrameError::PayloadTooLarge: return "payload too large";
        case FrameError::InvalidVersion: return "invalid version";
        case FrameError::Truncated: return "truncated frame";
        case FrameError::LengthMismatch: return "length mismatch";
        case FrameError::BadChecksum: return "bad checksum";
        case FrameError::UnexpectedTrailingBytes: return "unexpected trailing bytes";
    }
    return "unknown frame error";
}

Byte gaia_checksum(const Byte* data, const std::size_t length) noexcept {
    if (data == nullptr) {
        return 0;
    }
    return static_cast<Byte>(std::accumulate(data, data + length, 0U,
                                             [](unsigned sum, Byte byte) { return (sum + byte) & 0xFFU; }));
}

FrameError build_frame(const Frame& frame, Bytes& out) {
    if (frame.payload.size() > GAIA_MAX_PACKET_PAYLOAD) {
        return FrameError::PayloadTooLarge;
    }
    out.clear();
    out.reserve(GAIA_PACKET_HEADER_SIZE + frame.payload.size() + 1);
    out.push_back(frame.version);
    out.push_back(frame.flags);
    append_be16(out, static_cast<std::uint16_t>(frame.payload.size()));
    append_be16(out, frame.sequence);
    append_be16(out, frame.command);
    out.insert(out.end(), frame.payload.begin(), frame.payload.end());
    if ((frame.flags & FLAG_CHECK) != 0) {
        out.push_back(gaia_checksum(out.data(), out.size()));
    }
    return FrameError::Ok;
}

FrameError parse_frame(const Bytes& data, Frame& frame, std::size_t* consumed) {
    frame = Frame{};
    if (consumed != nullptr) {
        *consumed = 0;
    }
    if (data.size() < GAIA_PACKET_HEADER_SIZE) {
        return FrameError::Truncated;
    }
    if ((data[OFFS_VERSION] >> 4) != (GAIA_VERSION >> 4) || (data[OFFS_VERSION] & 0x0FU) != 0U) {
        return FrameError::InvalidVersion;
    }
    const Byte flags = data[OFFS_FLAGS];
    const std::size_t payload_length =
        (static_cast<std::size_t>(data[OFFS_PAYLOAD_LEN_H]) << 8) |
        static_cast<std::size_t>(data[OFFS_PAYLOAD_LEN_L]);
    if (payload_length > GAIA_MAX_PACKET_PAYLOAD) {
        return FrameError::LengthMismatch;
    }
    const bool has_checksum = (flags & FLAG_CHECK) != 0;
    const std::size_t total = GAIA_PACKET_HEADER_SIZE + payload_length + (has_checksum ? 1U : 0U);
    if (data.size() < total) {
        return FrameError::Truncated;
    }
    if (has_checksum && gaia_checksum(data.data(), total - 1) != data[total - 1]) {
        return FrameError::BadChecksum;
    }
    frame.version = data[OFFS_VERSION];
    frame.flags = flags;
    frame.sequence = static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(data[OFFS_SEQUENCE_H]) << 8) |
        static_cast<std::uint16_t>(data[OFFS_SEQUENCE_L]));
    frame.command = static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(data[OFFS_COMMAND_ID_H]) << 8) |
        static_cast<std::uint16_t>(data[OFFS_COMMAND_ID_L]));
    frame.payload.assign(data.begin() + static_cast<std::ptrdiff_t>(GAIA_PACKET_HEADER_SIZE),
                         data.begin() + static_cast<std::ptrdiff_t>(GAIA_PACKET_HEADER_SIZE + payload_length));
    if (consumed != nullptr) {
        *consumed = total;
    }
    // A complete frame followed by more bytes is still a successfully parsed frame:
    // the caller consumes `total` and parses the rest on the next iteration.
    if (data.size() > total) {
        return FrameError::UnexpectedTrailingBytes;
    }
    return FrameError::Ok;
}

FrameError build_command_frame(const std::uint16_t sequence, const std::uint16_t command,
                               const Bytes& payload, Bytes& out) {
    Frame frame;
    frame.flags = GAIA_FLAG_COMMAND | FLAG_CHECK;
    frame.sequence = sequence;
    frame.command = command;
    frame.payload = payload;
    return build_frame(frame, out);
}

std::vector<Bytes> segment_payload(const Bytes& payload, const std::size_t max_chunk) {
    std::vector<Bytes> chunks;
    if (max_chunk == 0 || max_chunk > GAIA_MAX_PACKET_PAYLOAD) {
        return chunks;
    }
    for (std::size_t offset = 0; offset < payload.size(); offset += max_chunk) {
        const std::size_t end = std::min(offset + max_chunk, payload.size());
        chunks.emplace_back(payload.begin() + static_cast<std::ptrdiff_t>(offset),
                            payload.begin() + static_cast<std::ptrdiff_t>(end));
    }
    return chunks;
}

std::optional<Bytes> PayloadAssembler::add(const Frame& frame) {
    chunks_.push_back(frame.payload);
    bytes_ += frame.payload.size();
    if ((frame.flags & FLAG_MORE) != 0) {
        return std::nullopt;
    }
    Bytes combined;
    combined.reserve(bytes_);
    for (const Bytes& chunk : chunks_) {
        combined.insert(combined.end(), chunk.begin(), chunk.end());
    }
    chunks_.clear();
    bytes_ = 0;
    return combined;
}

} // namespace opensoundctl
