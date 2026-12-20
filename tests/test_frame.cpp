/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "opensoundctl/gaia_frame.hpp"

#include <initializer_list>
#include <vector>

#include "test_support.hpp"

using namespace opensoundctl;
using namespace opensoundctl::test;

namespace {

Bytes bytes(std::initializer_list<int> values) {
    Bytes result;
    result.reserve(values.size());
    for (const int value : values) {
        result.push_back(static_cast<Byte>(value));
    }
    return result;
}

int test_golden_frame() {
    Frame frame;
    frame.flags = GAIA_FLAG_COMMAND | FLAG_CHECK;
    frame.sequence = 0x0102;
    frame.command = 0x0011;
    frame.payload = bytes({0x05, 0x01});
    Bytes encoded;
    OSCTL_CHECK(build_frame(frame, encoded) == FrameError::Ok);
    // golden: version, flags=FLAG_CHECK, len=2, seq=0x0102, cmd=0x0011, payload, checksum=0x6C
    OSCTL_CHECK(encoded == bytes({0x10, 0x40, 0x00, 0x02, 0x01, 0x02, 0x00, 0x11,
                                  0x05, 0x01, 0x6C}));
    Frame decoded;
    OSCTL_CHECK(parse_frame(encoded, decoded) == FrameError::Ok);
    OSCTL_CHECK(decoded.flags == frame.flags);
    OSCTL_CHECK(decoded.sequence == frame.sequence);
    OSCTL_CHECK(decoded.command == frame.command);
    OSCTL_CHECK(decoded.payload == frame.payload);
    return 0;
}

int test_checksum_rejection() {
    Bytes damaged = bytes({0x10, 0x40, 0x00, 0x02, 0x01, 0x02, 0x00, 0x11,
                           0x05, 0x01, 0x6D});
    Frame frame;
    OSCTL_CHECK(parse_frame(damaged, frame) == FrameError::BadChecksum);
    damaged.pop_back();
    OSCTL_CHECK(parse_frame(damaged, frame) == FrameError::Truncated);
    damaged.push_back(0x6C); // restore the valid checksum
    damaged.push_back(0);
    damaged.push_back(0);
    std::size_t consumed = 0;
    // A complete frame plus trailing bytes: frame is parsed, consumed is the frame length.
    OSCTL_CHECK(parse_frame(damaged, frame, &consumed) == FrameError::UnexpectedTrailingBytes);
    OSCTL_CHECK(consumed == 11);
    OSCTL_CHECK(frame.payload == bytes({0x05, 0x01}));
    OSCTL_CHECK(frame.sequence == 0x0102);
    return 0;
}

int test_validation() {
    Frame frame;
    frame.payload.assign(GAIA_MAX_PACKET_PAYLOAD + 1, 0);
    Bytes encoded;
    OSCTL_CHECK(build_frame(frame, encoded) == FrameError::PayloadTooLarge);
    frame.payload.clear();
    OSCTL_CHECK(build_frame(frame, encoded) == FrameError::Ok);
    OSCTL_CHECK(encoded.size() == GAIA_PACKET_HEADER_SIZE);
    encoded[OFFS_VERSION] = 0x21;
    OSCTL_CHECK(parse_frame(encoded, frame) == FrameError::InvalidVersion);
    encoded[OFFS_VERSION] = 0x11;
    OSCTL_CHECK(parse_frame(encoded, frame) == FrameError::InvalidVersion);
    encoded[OFFS_VERSION] = 0x10;
    encoded[OFFS_PAYLOAD_LEN_H] = 0xFF;
    OSCTL_CHECK(parse_frame(encoded, frame) == FrameError::LengthMismatch);
    return 0;
}

int test_segmentation() {
    Bytes payload;
    for (int i = 0; i < 600; ++i) {
        payload.push_back(static_cast<Byte>(i));
    }
    const auto chunks = segment_payload(payload);
    OSCTL_CHECK(chunks.size() == 3);
    OSCTL_CHECK(chunks[0].size() == GAIA_MAX_PACKET_PAYLOAD);
    OSCTL_CHECK(chunks[2].size() == 92);
    PayloadAssembler assembler;
    for (std::size_t i = 0; i < chunks.size(); ++i) {
        Frame frame;
        frame.command = 0x0013;
        frame.payload = chunks[i];
        frame.flags = (i + 1 < chunks.size()) ? FLAG_MORE : 0;
        const auto complete = assembler.add(frame);
        OSCTL_CHECK(complete.has_value() == (i + 1 == chunks.size()));
        if (complete) {
            OSCTL_CHECK(*complete == payload);
        }
    }
    OSCTL_CHECK(assembler.pending_chunks() == 0);
    OSCTL_CHECK(segment_payload(payload, 0).empty());
    return 0;
}

int body() {
    if (test_golden_frame() != 0) return 1;
    if (test_checksum_rejection() != 0) return 1;
    if (test_validation() != 0) return 1;
    if (test_segmentation() != 0) return 1;
    std::cout << "test_frame: golden frame, checksum, validation, segmentation OK\n";
    return 0;
}

} // namespace

int main() { return run(body); }
