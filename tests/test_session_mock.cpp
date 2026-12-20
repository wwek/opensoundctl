/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "opensoundctl/session.hpp"

#include <chrono>
#include <vector>

#include "opensoundctl/gaia_client.hpp"
#include "opensoundctl/registry.hpp"
#include "test_support.hpp"

using namespace opensoundctl;
using namespace opensoundctl::test;

namespace {

DeviceProfile load_profile() {
    ProfileRegistry registry;
    if (!registry.load_directory(default_profile_directory()).ok()) {
        throw std::runtime_error("cannot load profiles");
    }
    const DeviceProfile* profile = registry.find("soundbar_2014_spp");
    if (profile == nullptr) {
        throw std::runtime_error("test profile missing");
    }
    return *profile;
}

int body() {
    MockTransport transport;
    Session session(transport, load_profile());
    OSCTL_CHECK(session.state() == SessionState::Disconnected);
    std::uint8_t value = 0;
    OSCTL_CHECK(session.volume().get(value).code == StatusCode::NotConnected);

    OSCTL_CHECK(session.connect().ok());
    OSCTL_CHECK(session.state() == SessionState::Ready);

    transport.push_frame(make_response(0, 0x8201, {20}));
    OSCTL_CHECK(session.volume().get(value).ok());
    OSCTL_CHECK(value == 20);

    transport.push_frame(make_response(1, 0x000C, {1}));
    OSCTL_CHECK(session.volume().step(1).ok());
    OSCTL_CHECK(transport.written.size() == 2);
    OSCTL_CHECK(transport.written[1][OFFS_COMMAND_ID_H] == 0x00);
    OSCTL_CHECK(transport.written[1][OFFS_COMMAND_ID_L] == 0x0C);
    OSCTL_CHECK(transport.written[1][GAIA_PACKET_HEADER_SIZE] == 1);

    transport.push_frame(make_response(2, 0x0012, {1}));
    EqStyle style = EqStyle::Flat;
    OSCTL_CHECK(session.eq().get(style).ok());
    OSCTL_CHECK(style == EqStyle::Pop);

    transport.push_frame(make_response(3, 0x0816, {1, 1, 1, 0}));
    transport.push_frame(make_response(4, 0x8201, {18}));
    transport.push_frame(make_response(5, 0x0830, {1}));
    DeviceStatus status;
    std::string notes;
    OSCTL_CHECK(session.status(status, notes).ok());
    OSCTL_CHECK(status.volume.has_value() && *status.volume == 18);
    OSCTL_CHECK(status.subwoofer_connected.has_value() && *status.subwoofer_connected);
    OSCTL_CHECK(status.safety_mode.has_value() && *status.safety_mode);
    OSCTL_CHECK(status.source.has_value() && *status.source == "bluetooth");

    transport.push_frame(make_response(6, 0x0000, {0x01, 0x02}));
    transport.push_frame(make_response(7, 0x0001, {0x02, 0x03}));
    transport.push_frame(make_response(8, 0x0002, {0x41, 0x42, 0x00}));
    transport.push_frame(make_response(9, 0x001C, {0xE4}));
    transport.push_frame(make_response(10, 0x001D, {75}));
    DiagnosticInfo info;
    OSCTL_CHECK(session.info(info, notes).ok());
    OSCTL_CHECK(info.api_version.has_value() && *info.api_version == 0x0102);
    OSCTL_CHECK(info.application_version.has_value() && *info.application_version == "AB");
    OSCTL_CHECK(info.rssi.has_value() && *info.rssi == -28);
    OSCTL_CHECK(info.battery.has_value() && *info.battery == 75);

    session.close();
    OSCTL_CHECK(session.state() == SessionState::Disconnected);
    OSCTL_CHECK(session.volume().get(value).code == StatusCode::NotConnected);

    MockTransport direct;
    OSCTL_CHECK(direct.open() == TransportStatus::Ok);
    GaiaClient client(direct);
    Frame response;
    const auto start = std::chrono::steady_clock::now();
    const Result timed_out = client.request(0x0010, {}, response,
                                            std::chrono::milliseconds{5}, 2);
    const auto elapsed = std::chrono::steady_clock::now() - start;
    OSCTL_CHECK(timed_out.code == StatusCode::Timeout);
    OSCTL_CHECK(direct.written.size() == 2);
    OSCTL_CHECK(elapsed < std::chrono::milliseconds{1000});

    std::vector<Frame> events;
    client.set_event_handler([&events](const Frame& frame) { events.push_back(frame); });
    direct.push_frame(make_response(2, 0x0800, {0x09}));
    direct.push_frame(make_response(1, 0x0010, {0x01}));
    OSCTL_CHECK(client.request(0x0010, {}, response).ok());
    OSCTL_CHECK(events.size() == 1);
    OSCTL_CHECK(events.front().command == 0x0800);

    Bytes corrupt = make_response_bytes(2, 0x0010, {0x02});
    corrupt[corrupt.size() - 1] ^= 0xFFU;
    direct.push_rx(corrupt);
    direct.push_frame(make_response(2, 0x0010, {0x03}));
    OSCTL_CHECK(client.request(0x0010, {}, response).ok());
    OSCTL_CHECK(response.payload == Bytes{0x03});

    // Regression: one read returning an event frame and the matching response
    // back-to-back must deliver both, not resynchronise byte by byte.
    events.clear();
    Bytes joined = make_response_bytes(0, 0x0800, {0x0A});
    const Bytes joined_response = make_response_bytes(0, 0x0010, {0x55});
    joined.insert(joined.end(), joined_response.begin(), joined_response.end());
    direct.push_rx(joined);
    OSCTL_CHECK(client.request(0x0010, {}, response).ok());
    OSCTL_CHECK(response.payload == Bytes{0x55});
    OSCTL_CHECK(events.size() == 1);
    OSCTL_CHECK(events.front().payload == Bytes{0x0A});

    // A valid frame followed by one stray byte must still be accepted.
    events.clear();
    Bytes with_trailer = make_response_bytes(0, 0x0010, {0x77});
    with_trailer.push_back(0xEE);
    direct.push_rx(with_trailer);
    OSCTL_CHECK(client.request(0x0010, {}, response).ok());
    OSCTL_CHECK(response.payload == Bytes{0x77});
    client.reset_stream(); // discard the stray byte before the next case

    // Segmented response is reassembled at runtime before being matched.
    Frame first_part = make_response(0, 0x0010, {0xAA, 0xBB});
    first_part.flags = static_cast<Byte>(first_part.flags | FLAG_MORE);
    const Frame last_part = make_response(0, 0x0010, {0xCC});
    Bytes encoded_first;
    Bytes encoded_last;
    OSCTL_CHECK(build_frame(first_part, encoded_first) == FrameError::Ok);
    OSCTL_CHECK(build_frame(last_part, encoded_last) == FrameError::Ok);
    Bytes segmented;
    segmented.insert(segmented.end(), encoded_first.begin(), encoded_first.end());
    segmented.insert(segmented.end(), encoded_last.begin(), encoded_last.end());
    direct.push_rx(segmented);
    OSCTL_CHECK(client.request(0x0010, {}, response).ok());
    OSCTL_CHECK(response.payload == Bytes({0xAA, 0xBB, 0xCC}));

    // Default attempts=2 means first attempt times out, second succeeds.
    MockTransport retry_transport;
    OSCTL_CHECK(retry_transport.open() == TransportStatus::Ok);
    GaiaClient retry_client(retry_transport);
    retry_transport.set_read_hook([&retry_transport](Bytes& out, std::chrono::milliseconds) {
        if (retry_transport.written.size() < 2) {
            return TransportStatus::Timeout;
        }
        out = make_response_bytes(0, 0x0010, {0x42});
        return TransportStatus::Ok;
    });
    Frame retry_response;
    OSCTL_CHECK(retry_client.request(0x0010, {}, retry_response,
                                     std::chrono::milliseconds{5}).ok());
    OSCTL_CHECK(retry_transport.written.size() == 2);
    OSCTL_CHECK(retry_response.payload == Bytes{0x42});

    std::cout << "test_session_mock: state machine, capabilities, timeout, events, framing OK\n";
    return 0;
}

} // namespace

int main() { return run(body); }
